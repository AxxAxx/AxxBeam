# AxxBeam firmware OTA update — design

Date: 2026-07-24
Repos: `AxxAxx/AxxBeam` (firmware, public), `AxxAxx/AxxBeam_private` (Android app)

## Goal

Let a user update the AxxBeam lamp firmware from the Android app: the app checks GitHub
for a newer firmware release, compares it to the version running on the lamp, downloads the
`.bin`, and flashes it to the lamp over Bluetooth — as a smooth, reliable flow that **can
never brick the lamp**, even if the transfer is interrupted or corrupt.

## Why the obvious approach does not work

The lamp's existing `__OTA__` path jumps to the STM32 system ROM bootloader and expects a
host to flash it via the AN3155 USART protocol through the RN4871. This is **physically
impossible** over this hardware:

- The STM32G431 ROM bootloader UART is hard-wired to **8E1 (even parity)** — AN2606 Table 99
  for this exact part, and AN3155 requires even parity even on the `0x7F` autobaud byte.
- The RN4871 transparent UART is permanently **8N1** with no parity option (RN4870/71 user
  guide, Table 1-1). The link can never establish.
- Additionally, the ROM-bootloader path has no fail-safe: an interrupted write leaves no
  running app to re-enter the bootloader, and the sealed unit has no reachable BOOT0 → brick.

Therefore OTA must be driven by **our own** application-resident bootloader over the 8N1
transparent link, not ST's ROM bootloader.

## Constraints (measured from the hardware/firmware)

- STM32G431KBU6: **128 KB flash** (64 × 2 KB pages), **32 KB RAM**.
- No external flash or EEPROM on the board (confirmed against schematic + BOM) → the new
  image cannot be staged off-chip, and 32 KB RAM cannot hold a ~68 KB image → staging must
  be in internal flash.
- Flash programs in 64-bit doublewords, erases per 2 KB page.
- Top 4 pages already hold user data: page 60 health, 61 boot flags, 62 settings, 63 last
  power (see `flash.h`). These must not move (existing lamps have data there).
- Current app image is ~68 KB, but that is an `-O0` debug build; the release build is
  smaller. Even so, a true A/B dual-slot (two ≤52 KB copies) leaves almost no growth room.

## Architecture: single app slot + resident golden bootloader

Chosen over A/B dual-slot because there is no external flash and 128 KB is too tight for two
copies with headroom. Brick-safety does **not** depend on having two slots — it depends on
the bootloader being resident and write-protected.

### Flash memory map

| Region | Pages | Address | Size | Notes |
|--------|-------|---------|------|-------|
| Bootloader | 0–7 | 0x08000000 | 16 KB | Write-protected (WRP). Runs first, always. |
| Application | 8–58 | 0x08004000 | 102 KB | OTA target. ~68 KB image fits with headroom. |
| App metadata | 59 | 0x0801D800 | 2 KB | Image length + CRC32 + valid-marker |
| User data | 60–63 | 0x0801E000 | 8 KB | health / boot flags / settings / last power — unchanged |

App metadata (image size, CRC32, valid-marker magic) is stored in its own page (59) so it is
erased/rewritten with each update, never shares a page with the user data pages, and is
written strictly after the image.

### Boot sequence (bootloader, runs on every reset)

1. Init clock (HSI, no PLL — same as app), CRC, and — if not already running — the IWDG;
   kick the IWDG.
2. **Enter OTA-receive mode if ANY of:**
   - the OTA-request backup register magic is set (app asked for update), OR
   - the stored app is invalid (marker missing or CRC mismatch), OR
   - the button is held at power-on (hardware recovery path — recovers even a valid but
     boot-looping image without SWD).
3. Otherwise set `SCB->VTOR = 0x08004000` and jump to the app.

### OTA-receive mode

1. Clear the OTA-request backup register (consume it).
2. Talk to the phone over the RN4871 transparent UART (8N1, 115200) using the custom framed
   protocol below. The RN4871 keeps its provisioned name and re-advertises after the reset;
   the phone reconnects to the bootloader.
3. On `START`: record image length + expected CRC32.
4. Erase the app region **valid-marker first** (so the app is immediately marked invalid),
   then erase the rest of the app slot.
5. Write `DATA` chunks as 64-bit doublewords, kicking the IWDG between pages.
6. On `END`: read the written image back, compute CRC32, compare to the expected value.
   - Match → write the valid-marker LAST → reply success → reset (bootloader then jumps to
     the new app).
   - Mismatch → do **not** write the marker → reply failure → stay in receive mode.

## Brick-safety invariants (the core requirement)

These are non-negotiable and must be verified in code review and bench testing:

1. **The bootloader is never erased or overwritten by an update.** The runtime guarantee is
   (b): the bootloader's own flash routine (`flash_begin`/`flash_program_dw`) refuses any
   erase/program of a page below `APP_START_PAGE`, and every OTA write routes through it.
   (a) option-byte write protection (WRP) on pages 0–7 is an additional defense against
   bootloader bugs (wild pointers); it is **set once at first install / factory programming**
   via STM32CubeProgrammer (see the first-install note), not by the firmware itself.
2. **The bootloader is fully self-contained.** It configures its own clock, UART, CRC, flash,
   and IWDG, and references nothing in the app region. A blank/corrupt app cannot stop the
   bootloader from running and re-receiving.
3. **The app is entered only when valid.** Jump is gated on marker-present AND CRC32 match.
   Any partial/corrupt image → stay resident, wait for re-flash over BLE.
4. **The valid-marker is written last, only after full read-back CRC verification.** A partial
   write can never look valid.
5. **Invalidate-before-write ordering.** The marker is erased before any image bytes are
   written, so a power loss at any point leaves the app marked invalid (never stale-valid
   with new partial code).
6. **The IWDG is kicked throughout receive and flash.** The IWDG survives the soft reset from
   the app; the bootloader must kick it in its receive loop and between every flash page op,
   or the watchdog would reset mid-erase. This is a specific brick vector and is explicitly
   handled.
7. **Hardware recovery path (the guarantee).** Holding the button at power-on forces
   OTA-receive mode (the bootloader reads the Hall sensor via ADC), so a firmware that is
   CRC-valid but boot-loops can always be recovered over BLE without opening the lamp,
   regardless of power state. The boot-attempt counter (invariant added below) is a
   best-effort *automatic* complement: it survives soft/IWDG resets but NOT a power cycle
   (the board has no VBAT battery), so it can auto-trap a soft-reset boot loop but relies on
   the button for a user who power-cycles a dead lamp. The button path is the real guarantee;
   the counter is a convenience.
8. **Atomic, ordered flash writes only.** No code path erases the app region without
   immediately proceeding to (attempt to) rewrite it while in receive mode with the phone
   connected; the receive loop owns the whole erase→write→verify→mark sequence.

Consequence: the only unrecoverable state would require the write-protected bootloader itself
to be damaged, which OTA cannot do. Every interrupted/corrupt OTA leaves a lamp that boots
into the bootloader and accepts a fresh image.

### Implementation note: program flash from RAM (found during bring-up)

The STM32G431 has a single flash bank. During a 64-bit doubleword program the two 32-bit
stores must occur with no flash instruction-fetch between them, or the controller raises a
programming-sequence error. The existing settings code (a few doublewords, always
cache-hot) never trips this, but writing a full ~47 KB image (~5,850 doublewords) does once a
cache eviction slips a fetch into the sequence. The bootloader therefore runs its doubleword
programmer (`ram_program_dw`) from RAM (`.RamFunc`), so no flash access can happen mid-write.
The bootloader also reports the flash status register + address in its OTA error frame so a
flash failure is diagnosable from the app without a debugger.

## Custom OTA protocol (8N1, over RN4871 transparent UART)

- Framed packets: `SOF(0x7E) | TYPE | LEN(2) | PAYLOAD | CRC16`. A length-based framer with
  timeout resync recovers from a dropped byte; the module's `%...%` status strings are
  filtered (they never begin with SOF and fail CRC).
- Types: `START` (image length + CRC32), `DATA` (offset + up to 64-byte chunk), `END`,
  each answered `ACK`/`NACK(reason)`. Chunks are ≤64 bytes to respect the RN4871 128-byte
  buffer. NACK triggers retransmit of that chunk; repeated failure aborts safely (app stays
  invalid, lamp stays in bootloader).
- The phone side implements the same protocol in the app.

## First install (one-time, per lamp, wired)

Existing lamps run a monolithic app at 0x08000000. Installing this scheme the first time
requires an **SWD flash** of the combined image once per lamp. All later updates are OTA.

Steps (STM32CubeProgrammer, ST-LINK on the TC2030 header):

1. Flash `AxxBeam-<ver>-full.bin` (bootloader + app + valid marker) at address `0x08000000`.
   This preserves the user-data pages (60–63), so settings/health survive.
2. Set write protection on the bootloader pages so a future bug can never erase it:
   in the Option Bytes tab set `WRP1A` to protect pages 0–7 (WRP1A_STRT=0, WRP1A_END=7),
   then Apply. (Equivalent CLI: `STM32_Programmer_CLI -c port=SWD -ob WRP1A_STRT=0x0 WRP1A_END=0x7`.)

After this, the app updates itself over BLE; WRP never needs touching again.

## CI/CD (firmware repo)

Mirror the AxxPD pipeline:

- `build.yml`: on push/PR to main, build the release firmware with the ARM GCC toolchain,
  report size, upload the ELF artifact.
- `release.yml`: on tag `v*`, build release firmware, produce `AxxBeam-<tag>.bin` and
  `.elf`, publish a GitHub Release with `generate_release_notes`.
- A release build configuration is added (only a Debug config exists today).
- Versioning: tag `vX.Y` ↔ firmware `major.minor` (`__VERSION__`) ↔ release asset
  `AxxBeam-vX.Y.bin`. The app compares the lamp version to the latest release tag.

## App (update check + flashing)

- New "Firmware update" section (in the Settings tab or its own tab): "Check for updates".
- `HttpsURLConnection` (built-in) → `GET /repos/AxxAxx/AxxBeam/releases/latest` → parse
  `tag_name` + the `.bin` asset URL with `org.json` (built-in). Needs the `INTERNET`
  permission.
- Compare latest tag to the lamp's `__VERSION__` (already implemented). If newer, show
  "Update available: X.Y → A.B" with release notes and an Update button.
- Update: download `.bin` → verify size → send `__OTA__` → wait for the bootloader to
  re-advertise and reconnect → run the OTA protocol with a progress bar → on success wait
  for reboot and re-query `__VERSION__` to confirm.
- UX safety: keep-screen-on during flashing; clear "keep the lamp powered and phone close"
  warning; retry/resume on chunk failure; honest failure messages that state the lamp is
  still safe and can be retried.

## Testing

- Phases 1–2 (CI, app update-check/download) are verifiable in CI and app builds.
- Phase 3 (bootloader) and Phase 4 (app flashing) build clean and pass code review, but
  **must be bench-tested on a real lamp with SWD recovery available** before use on any
  sealed unit: verify (a) normal boot→app jump, (b) full OTA cycle, (c) power-pull at
  several points during erase/write/verify each leaves a recoverable lamp, (d) button-hold
  recovery of a deliberately-corrupted app, (e) WRP actually protects the bootloader.

## Out of scope / deferred

- A/B dual-slot with auto-rollback of valid-but-buggy firmware (not possible without more
  flash / external storage). Recovery from a bad-but-valid image is manual: re-flash a prior
  release over BLE, or button-hold recovery.
- Signed/encrypted firmware images (could be added later; CRC32 protects integrity, not
  authenticity).
