# Flashing AxxBeam

How to build the firmware, do the one-time wired install of the bootloader + app,
and do normal wireless updates.

**Short version**
- **First time on a lamp (or recovery):** flash `AxxBeam-<ver>-full.bin` at `0x08000000`
  over SWD, then set write protection once.
- **After that:** update wirelessly from the Android app's **Firmware** tab.

The flash layout (see `AxxBeam_bootloader/bl_layout.h`):

| Region | Pages | Address | Contents |
|--------|-------|---------|----------|
| Bootloader | 0–7 | `0x08000000` | resident, write-protected |
| Application | 8–58 | `0x08004000` | OTA target |
| App metadata | 59 | `0x0801D800` | valid marker (image length + CRC-32) |
| User data | 60–63 | `0x0801E000` | settings / health — never erased by an update |

---

## 1. Get the images

Either download the two `.bin` files from the GitHub release (built automatically by
`.github/workflows/release.yml` on every `v*` tag), or build them locally.

**Build locally** — needs `arm-none-eabi-gcc` and `make`. They ship with STM32CubeIDE; add
these two folders to `PATH` (adjust the version suffix to your install):

```
C:\ST\STM32CubeIDE_1.14.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.13.3.rel1.win32_1.0.0.202411081344\tools\bin
C:\ST\STM32CubeIDE_1.14.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.make.win32_2.2.0.202409170845\tools\bin
```

Then, from `AxxBeam_firmware`'s parent (this repo root):

```
make -C AxxBeam_firmware        # -> AxxBeam_firmware/build/AxxBeam.bin        (app,  0x08004000)
make -C AxxBeam_bootloader      # -> AxxBeam_bootloader/build/AxxBeam_bootloader.bin (0x08000000)
py tools\mkfirmware.py --bootloader AxxBeam_bootloader\build\AxxBeam_bootloader.bin --app AxxBeam_firmware\build\AxxBeam.bin --version v4.4 --outdir .
#   -> AxxBeam-v4.4.bin       (OTA image: app only)
#   -> AxxBeam-v4.4-full.bin  (SWD image: bootloader + app + marker)
```

(Use `py`, not `python3` — the latter is the Windows Store shim and fails.)

---

## 2. First install / recovery — wired, over SWD (once per lamp)

Needs an ST-LINK (e.g. STLINK-V3MINIE) on the TC2030 header (GND, 3V3, NRST, SWCLK, SWDIO)
and [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html). CLI at
`C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe`.

```
# verify the target is seen
STM32_Programmer_CLI -c port=SWD mode=UR

# flash bootloader + app + marker in one shot (preserves user data pages 60-63)
STM32_Programmer_CLI -c port=SWD mode=UR -d AxxBeam-v4.4-full.bin 0x08000000 -v

# run it
STM32_Programmer_CLI -c port=SWD mode=UR -rst
```

The lamp should boot normally (idle LED pulses, button turns the beam on). If the status LED
instead blinks fast and steady, the bootloader is in update mode (app not valid) — recheck the
image.

**Write-protect the bootloader (one time, after you're happy it boots):**

```
STM32_Programmer_CLI -c port=SWD mode=UR -ob WRP1A_STRT=0x0 WRP1A_END=0x7
```

This stops any future bug from erasing the bootloader. To *replace* the bootloader later you
must first remove the protection (set start > end, i.e. an empty region):

```
STM32_Programmer_CLI -c port=SWD mode=UR -ob WRP1A_STRT=0x3F WRP1A_END=0x0
```

---

## 3. Normal updates — wireless, from the app

1. Bump `minor_version` in `AxxBeam_firmware/Core/Src/main.c`, commit, then tag & push:
   ```
   git tag v4.4 && git push origin v4.4
   ```
   CI builds and attaches `AxxBeam-v4.4.bin` (+ `-full.bin`, `.elf`) to the release.
2. In the app: **Firmware** tab → **Check for updates** → **Update now**.
   The lamp reboots into the bootloader, receives the app image over BLE, verifies its CRC-32,
   writes the marker, and reboots into the new firmware. The app confirms the new version.

Keep the lamp powered and the phone close during the transfer (~1–2 min).

---

## 4. If a firmware misbehaves

The bootloader can never brick the lamp: an interrupted or corrupt update just leaves it
waiting for a good image. To recover:

- **Force update mode:** hold the lamp button while connecting power. The status LED blinks
  fast; connect with the app and flash a good release. This works even if the installed
  firmware is valid but boot-loops.
- **Last resort:** re-flash `AxxBeam-<ver>-full.bin` over SWD (section 2).

---

## 5. The Android app

```
# build (from App/)
$env:JAVA_HOME = "C:\Program Files\Android\Android Studio\jbr"
.\gradlew.bat assembleDebug

# install on a USB-connected phone
adb install -r App\app\build\outputs\apk\debug\app-debug.apk
```
