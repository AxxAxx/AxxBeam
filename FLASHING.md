# Building and flashing

A lamp needs to be flashed by cable once. After that it can be updated from the Android app.

| Release file | Use |
|---|---|
| `AxxBeam-<version>-full.bin` | Bootloader and firmware, for flashing by cable |
| `AxxBeam-<version>.bin` | Firmware only, used by the app |

## Building

You need `make`, Python 3 and `arm-none-eabi-gcc` 13.3. STM32CubeIDE includes make and the compiler, in its `plugins` folder.

```
make -C AxxBeam_firmware
make -C AxxBeam_bootloader
python tools/mkfirmware.py --bootloader AxxBeam_bootloader/build/AxxBeam_bootloader.bin --app AxxBeam_firmware/build/AxxBeam.bin --version v4.7
```

## Flashing by cable

Connect an ST-LINK to the TC2030 header (GND, 3V3, NRST, SWCLK, SWDIO) and install [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html).

```
STM32_Programmer_CLI -c port=SWD mode=UR -d AxxBeam-v4.7-full.bin 0x08000000 -v
STM32_Programmer_CLI -c port=SWD mode=UR -rst
```

Settings are kept. If the blue LED blinks fast afterwards, the lamp has no valid firmware and is waiting for an update.

When the lamp starts normally, write-protect the bootloader:

```
STM32_Programmer_CLI -c port=SWD mode=UR -ob WRP1A_STRT=0x0 WRP1A_END=0x7
```

Remove the protection before flashing a new bootloader:

```
STM32_Programmer_CLI -c port=SWD mode=UR -ob WRP1A_STRT=0x3F WRP1A_END=0x0
```

Wireless updates never replace the bootloader. Lamps with a bootloader older than 4.6 must be flashed by cable once to get the button menu, and those from 4.3 and 4.4 also to make wireless updates work.

## Recovery

If the firmware does not start, hold the button while connecting power and keep holding for 8 seconds until the blue LED blinks fast. Then connect with the app and install a release. If that does not work, flash by cable.

## Flash layout

| Pages | Address | Contents |
|---|---|---|
| 0–7 | `0x08000000` | Bootloader |
| 8–58 | `0x08004000` | Firmware |
| 59 | `0x0801D800` | Image length and CRC-32 |
| 60–63 | `0x0801E000` | Settings, paired phones and health log |

The update protocol is described in [ota_protocol.h](AxxBeam_bootloader/ota_protocol.h).

## Making a release

Set `major_version` and `minor_version` in `AxxBeam_firmware/Core/Src/main.c`, then push a tag with the same number, for example `v4.7`. GitHub Actions builds the files and publishes the release.
