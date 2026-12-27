# AxxBeam

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)

AxxBeam is a high-power headlamp for enduro riding. I started it because the lamps on the market were expensive, oddly designed and rarely lived up to their specifications.

This repository contains the firmware, the bootloader and the light measurements.

![AxxBeam](images/AxxBeam_ISO_cropped.jpg)

## Specifications

| | |
|---|---|
| Light output | 8,332 lm, 46,271 cd (measured) |
| Throw | about 430 m |
| Beam | 20° (50 %), 42° (10 %) |
| LEDs | 8x Cree XM-L2 with LEDiL optics |
| LED driver | LT3741 |
| Microcontroller | STM32G431KBU6 |
| Bluetooth | Microchip RN4871 |
| Input | 7–20 V, 90 W (7.5 A at 12 V) |
| Weight | 210 g |
| Housing | CNC-machined aluminium, 3 mm polycarbonate glass with O-ring |
| Switch | Magnetic (Hall sensor) |
| Cable | 500 mm with Anderson Powerpole connector |
| Mount | GoPro style, M4 holes on the back |

The lamp was measured by [OliNo Labs](https://www.olino.org) at 17.6 V and 102.6 W (test 20260304.001). Colour temperature is 5018 K and CRI is 71. The data is available as [IES](other/Axel-Axxbeam.IES) and [EULUMDAT](other/Axel-Axxbeam_eulumdat.ldt).

![Driver and LED boards](images/AxxBeam_PCBx2.jpg)

The driver electronics and the LEDs sit on separate boards. The LED board has an aluminium core and passes its heat straight into the housing.

![Helmet bracket](images/AxxBeam_Helmet_Bracket.jpg)

## Using the lamp

| Button | Lamp off | Lamp on |
|---|---|---|
| Short press | – | Next power level |
| Hold 0.8 s | Turn on | Turn off |
| Hold 4 s | SOS | SOS |

A short press ends SOS and returns to normal light. A long press turns the lamp off.

The blue LED shows what the lamp is doing while it is on:

| Blue LED | Meaning |
|---|---|
| Off | Normal |
| Solid | Hot, output reduced |
| Blinking | Low battery, output reduced |
| Fast blinking | Temperature sensor fault, output limited to 20 % |

Output is reduced gradually above 75 °C. On a low battery the lamp dims down to 5 %, then dips twice and switches to a 2 % reserve mode to get you home. Below 7 V it turns off.

## Settings

Settings can be changed with the button or in the Android app.

1. Hold the button while connecting power. Release it when the blue LED turns solid.
2. The blue LED flashes 10 times. The menu then blinks 1, 2, 3 and so on.
3. Short press after the number you want. The main light confirms it with the same number of blinks.
4. Choose the option in the same way.
5. Long press to save and exit. 10 quick flashes mean saved, 3 slow blinks mean that saving failed.

If you hold the button for more than 8 seconds in step 1, the lamp goes into update mode instead. Release and press once to get to the settings.

| Menu | Options (default in bold) |
|---|---|
| 1. Power levels | 1: 5/20/50/70/100 %<br>**2: 5/50/100 %**<br>3: 5/100 %<br>4: 5/70 %<br>5: 100 %<br>6: 50 %<br>7: 5 % |
| 2. Power source | **1: 3S Li-ion** (dims from 9.6 V, reserve at 8.7 V)<br>2: 4S Li-ion (12.8 V, 11.6 V)<br>3: 12 V lead acid (11.5 V, 10.5 V)<br>4: DC supply, 7–20 V (7.1 V, no reserve) |
| 3. Start-up | **1: Start with the button**<br>2: Start when power is connected |
| 4. Power level at start | **1: Lowest**<br>2: Last used<br>3: Last used plus one step |
| 5. Blue LED when off | **1: Pulse**<br>2: Breathe<br>3: Off |
| 6. Factory reset | 1: Yes, also removes paired phones<br>2: No |
| 7. Firmware version | Blinks the major, then the minor number |

The SOS gesture can only be turned off in the app.

The button menu needs bootloader 4.6 or newer. Older lamps have to be [flashed once by cable](FLASHING.md#flashing-by-cable).

## Bluetooth

The lamp shows up as `AxxBeam_XXXX`. The Android app shows temperature, voltage and power, changes settings and updates the firmware.

From firmware 4.7 a phone must be paired before it can control the lamp:

1. Turn the light off and connect with the app.
2. Press **PAIR** in the Settings tab. The blue LED double flashes.
3. Short press the button on the lamp within 12 seconds.

The lamp remembers four phones. A fifth replaces the oldest.

Pairing protects the controls only. Anyone in range can read the telemetry and settings, and the key is sent unencrypted at the moment of pairing.

The commands are listed at the top of [main.c](AxxBeam_firmware/Core/Src/main.c) and the signature format is described in [ble_auth.h](AxxBeam_firmware/Core/Inc/ble_auth.h).

## Firmware updates

1. Turn the light off and connect with the app.
2. Press **Check for updates** and **Update now** in the Firmware tab.
3. When the blue LED blinks fast, short press the button on the lamp within 12 seconds.

Keep the lamp powered and the phone close. If an update is interrupted, the lamp waits in update mode until it receives a complete image.

Lamps that were first flashed with 4.3 or 4.4 cannot finish a wireless update and must be flashed by cable first. See [FLASHING.md](FLASHING.md) for this and for building the firmware yourself.

## License

[GPL v3](LICENSE). The ST and ARM files in `AxxBeam_firmware/Drivers` have their own licenses.

There is no warranty. Build and use it at your own risk, and have fun!

![AxxBeam in mud](images/AxxBeam_in_mud.jpg)
