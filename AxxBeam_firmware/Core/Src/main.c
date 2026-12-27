/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2021 STMicroelectronics.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by ST under BSD 3-Clause license,
  * the "License"; You may not use this file except in compliance with the
  * License. You may obtain a copy of the License at:
  *                        opensource.org/licenses/BSD-3-Clause
  *
  ******************************************************************************
*/

/*
* 	+-----------------------------------+
* 	|   AxxBeam Specifications          |
*	+-----------------------------------+
*
*	Weight: 210 g
*	Input voltage: 7-20 V
*	Electrical Power: 90 W (e.g 7,5 A at 12 V)
*	Light flux: 8332 lm (measured)
*	LEDs: 8 CREE XM-L2
*	Glass: 3 mm thick Polycarbonate
*	Cord: 500 mm long, 4.7 mm diameter with Andersson PowerPole 15 connector.
*	Mount: GoPro mount
*	Light intensities: 5%, 50%, 100% (Configurable)
*	Temperature regulation: At max temperature the lamp will dim down in order to not over heat.
*
*
* 	+-----------------------------------+
* 	|   AxxBeam Programming Interface   |
* 	+-----------------------------------+
*	Settings done with this programming interface will be written to non-volatile flash memory.
*
* 	Hold button during start-up (plugging in power), the blue light turns solid. Release it
* 	within 8 seconds to enter programming mode. (Held longer, the bootloader enters firmware
* 	update mode instead and the blue light blinks fast. Release and press the button once more
* 	to get from there to programming mode.)
* 	Blue indicator light will flash 10 times rapidly to confirm programming mode.
* 	Blinks for the top level menu will follow and be repeated: 1 BLINK ---(delay)--- 2 BLINK ---(delay)--- 3 BLINK.
* 	To enter a sub-menu, short press the button after the chosen blink sequence.
* 	The main LEDs will confirm the chosen sub-menu with the same number of blinks
* 	The sub-menu will be presented in a similar way as the main menu
* 	1 BLINK ---(delay)--- 2 BLINK ---(delay)--- 3 BLINK and so on....
* 	To select a setting, short press the button and the main LEDs will once again confirm the selection.
* 	The main menu will once again be presented.
* 	To exit the menu, long press the button.
* 	The blue indication light will flash 10 times rapidly and the lamp will exit programming mode and boot up as normal.
*
* 	Eg. To change the power source to 12V lead acid battery:
* 		- Hold button while plugging in the lamp to a power source
* 		- The blue indicator light turns solid, release the button, it flashes 10 times rapidly
* 		- 1 BLINK --- 2 BLINK ---(short button press) --- (2 BLINK with the main LEDs as confirmation for entering sub-menu 2) ---
* 		- 1 BLINK --- 2 BLINK --- 3 BLINK ---(short button press)--- (3 BLINK with the main LEDs as confirmation for choosing setting 3) ---
* 		- 1 BLINK --- (long button press) --- The blue indicator light flashes 10 times rapidly and the programming interface is exited.
*
*	- Top level menu
*		- Sub-menu
*
*	1 BLINK (Power modes)
*		1 BLINK: Power modes -> [5%, 20%, 50%, 70%, 100%]
*		2 BLINK: Power modes -> [5%, 50%, 100%] (default)
*		3 BLINK: Power modes -> [5%, 100%]
*		4 BLINK: Power modes -> [5%, 70%]
*		5 BLINK: Power modes -> [100%]
*		6 BLINK: Power modes -> [50%]
*		7 BLINK: Power modes -> [5%]
*
*	2 BLINK (Power source, The LEDs will dim down at the end of the battery capacity.
*	         On an empty battery the lamp latches into a ~2 W reserve ("get home") mode
*	         after two quick dips of the main beam; replacing the battery releases it.)
*		1 BLINK: 3S Li-ion Pack (dims from 9.6 V down to 5% LED power at 8.7 V, then reserve) (default)
*		2 BLINK: 4S Li-ion Pack (dims from 12.8 V down to 5% LED power at 11.6 V, then reserve)
*		3 BLINK: 12V Lead Acid battery (dims from 11.5 V down to 5% LED power at 10.5 V, then reserve)
*		4 BLINK: DC Source (7 V - 20 V, no reserve mode)
*
*	3 BLINK (Start-up sequence)
*		1 BLINK: Start LEDs with button (default)
*		2 BLINK: Start Automatically when power is available
*
*	4 BLINK (Remember last power setting)
*		1 BLINK: The lamp always start at the lowest power setting of the chosen power modes (default)
*		2 BLINK: The lamp remembers the current power setting when it shut down, once started again this is the power setting used.
*		3 BLINK: The lamp remembers the current power setting when it shut down, once started again this power setting PLUS ONE STEP is used.
*
*	5 BLINK (Idle indicator LED)
*		1 BLINK: Pulse mode (Default)
*		2 BLINK: Breath mode
*		3 BLINK: Indicator LED off
*
*	6 BLINK (Factory reset)
*		1 BLINK: Reset all parameters to Default?  YES (also removes all paired phones)
*		2 BLINK: Reset all parameters to Default?  NO
*
*	7 BLINK (Version info)
*
*
* 	+-----------------------------------+
* 	|   AxxBeam BLE Interface           |
* 	+-----------------------------------+
*	Line-based commands over the transparent UART BLE service (lines end
*	with CR or LF). Used by the AxxBeam Android app.
*
*	Commands marked [S] control the lamp and are only accepted with the
*	signature of a paired phone, see ble_auth.h for the format. Unsigned:
*	"AUTHERR:PAIR" ("SETERR:PAIR" for __SET__). Wrong signature: "AUTHERR:SIG".
*
*	__SHORTPRESS__      [S] Acts as a short button press
*	__LONGPRESS__       [S] Acts as a long button press
*	__VERSION__             Reply: "AxxBeam Version: <major>.<minor>"
*	__HEALTH__              Reply: one line with the health log
*	__OTA__                 Reset into the resident bootloader for a BLE firmware update.
*	                        Refused while the light is on, and must be confirmed with a
*	                        short press on the lamp's own button within 12 s.
*	__GETSET__              Reply: "SETTINGS:a,b,c,d,e,f" (current settings)
*	__PAIR__:<id>           Pair a phone. id = 8 hex digits chosen by the app. Refused
*	                        while the light is on; must be confirmed with a short press
*	                        on the lamp's own button within 12 s (blue LED: double
*	                        flashes). Reply: "PAIR:PRESS", then "PAIRED:<slot>,<key>,<tag>"
*	                        or "PAIRERR:<ID|LIGHT|BUSY|WAIT|RNG|SAVE|CANCEL>"
*	__AUTH__:<id>           Reply: "AUTH:<slot, or - if not paired>,<nonce>,<last counter>,
*	                        <bootloader: 2 = 4.6 or newer, 1 = older>", "AUTH:ERR"
*	__SET__:a,b,c,d,e,f [S] Validate, save to flash and apply the settings
*	                        immediately (no reboot). Reply: "SETOK:..." with
*	                        the values read back from flash after saving, or
*	                        "SETERR:<PARSE|RANGE|SAVE|PAIR>" and nothing changed.
*
*	Settings word layout (a..f above; a..e use the blink menu numbering):
*	[0] Power modes (1-7)          [1] Power source (1-4)
*	[2] Start-up sequence (1-2)    [3] Remember last power setting (1-3)
*	[4] Idle indicator LED (1-3)   [5] SOS gesture on 4 s button hold
*	                                   (1=enabled, 2=disabled; app-only
*	                                   setting, not in the blink menu. 0 in
*	                                   settings saved by older firmware and
*	                                   means enabled.)
*/

/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "moving_average.h"
#include "TMP1075.h"
#include "flash.h"
#include "ble_auth.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* Independent watchdog: LSI/64 with full reload gives a ~8.2 s timeout.
 * Kicked from every loop that can legitimately run long (blink sequences,
 * BLE setup, settings menu, main loop). Cannot be stopped once started. */
#define WATCHDOG_KICK() (IWDG->KR = 0x0000AAAAU)

/* Hand-off to the resident AxxBeam bootloader (flash pages 0-7) for an OTA
 * update. On __OTA__ the app writes this magic to backup register 0 and resets;
 * the bootloader, which runs first on every boot, sees it and enters OTA-receive
 * mode. Backup register 1 is a boot-attempt counter the bootloader uses to trap
 * a boot-looping image; the app clears it once it is running. These values MUST
 * match AxxBeam_bootloader/bl_layout.h. */
#define OTA_REQUEST_MAGIC     0x07A00007U
#define BKP_BOOT_ATTEMPTS_IDX 1U
/* Written by the bootloader on every boot. MENU: the button was held at power-on
 * and released again, open the settings menu. NONE: normal start. Anything else:
 * a bootloader older than 4.6, which does not know this register. */
#define BKP_BOOT_REQUEST_IDX  2U
#define BOOT_REQUEST_MENU     0x3E9B0001U
#define BOOT_REQUEST_NONE     0x3E9B0000U

/* __OTA__ and __PAIR__ must be confirmed with the lamp's own button. The
 * app sends its last PING ~15.5 s after __OTA__; leave time for the reset and
 * the bootloader's image check. */
#define BUTTON_CONFIRM_MS     12000U
/* A stranger could keep asking until somebody happens to press the button. After
 * this many unconfirmed requests, further ones are refused for a while (or until
 * the lamp is unplugged). */
#define CONFIRM_MAX_REQUESTS  3
#define CONFIRM_LOCKOUT_MS    600000U

/* SOS: how long an element must have been lit before the battery voltage is a
 * loaded reading (the voltage moving average spans ~15 ms). */
#define SOS_VOLTAGE_SETTLE_MS 50U

/* The application is linked to start at flash page 8; the bootloader occupies
 * pages 0-7. Must match the application linker script and bl_layout.h. */
#define APP_BASE_ADDR         0x08004000U

/* Thermal regulation: PI controller that computes a power ceiling holding
 * the PCB temperature at maxTemp. Below maxTemp the ceiling saturates at
 * 100 % and has no effect. */
#define THERMAL_KP 10.0f  // % power per degC of temperature error
#define THERMAL_KI 0.5f   // % power per degC per second
/* The limiter must not leave a rider in the dark: it keeps this much power up
 * to 90 degC, then takes it back evenly to nothing at the cutoff. */
#define THERMAL_FLOOR 5.0f         // % power
#define THERMAL_CUTOFF_TEMP 95.0f  // degC

/* The TMP1075 has a new value every ~28 ms; reading it faster is pointless. */
#define TEMP_READ_INTERVAL_MS 50U
/* Temperature sensor fault handling: after this many consecutive failed
 * reads (0.5 s) the sensor is considered dead. Over-temperature protection is
 * blind without it, so power is limited to a safe ceiling and the status
 * LED blinks rapidly. A dead sensor is tried less often (a stuck I2C bus blocks
 * for up to 100 ms per try) and must work for 1 s before it is trusted again. */
#define TEMP_SENSOR_FAULT_LIMIT 10
#define TEMP_SENSOR_GOOD_READS 20
#define TEMP_RETRY_INTERVAL_MS 500U
#define TEMP_FAULT_POWER_CEILING 20.0f  // % power allowed with a dead sensor

/* Battery reserve ("get home") mode: when the battery stays below its
 * chemistry-specific empty threshold for RESERVE_DEBOUNCE_MS under load,
 * latch to a small fixed power instead of running the pack down to the
 * 7 V electronics limit. Releases only when the voltage rises well above
 * the threshold, i.e. the battery was replaced. */
#define RESERVE_POWER 2.0f          // % power in reserve mode (~2 W)
#define RESERVE_DEBOUNCE_MS 5000    // must stay below threshold this long

/* Settings storage: 6 setting words followed by a CRC word */
#define SETTINGS_WORDS 6

/* Health log storage */
#define HEALTH_MAGIC 0x48501001U

/* Boot flags page (FLASH_USER_FIRST_START_ADDR). Word 0: first-boot init
 * done. Word 1: RN4870/71 setup verified end-to-end. Then the table of paired
 * phones. All live in the same flash page and must always be written together
 * (boot_page_save): a page write erases the whole page first. */
#define FIRST_BOOT_MAGIC 0xAAAAAAAAU
#define BLE_SETUP_DONE_MAGIC 0xB1E5E701U
#define BOOT_FLAG_WORDS 2
#define FLASH_USER_PAIRING_ADDR (FLASH_USER_FIRST_START_ADDR + BOOT_FLAG_WORDS*8) // one word per 8 bytes

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

CRC_HandleTypeDef hcrc;

DAC_HandleTypeDef hdac3;

I2C_HandleTypeDef hi2c2;

OPAMP_HandleTypeDef hopamp1;

TIM_HandleTypeDef htim3;

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
uint8_t major_version = 4;
uint8_t minor_version = 7;

char buffer[40]; //Buffer for UART print
uint8_t byte; // one received character
volatile int line_valid = 0;
#define LINEMAX 96 // Longer than any command (signed __SET__: 53) plus LINE_DROP
#define LINE_DROP 32 // Oldest characters discarded when the line is full
static char line_buffer[LINEMAX]; // Holding buffer with space for terminating NUL
static char rx_buffer[LINEMAX]; // Local holding buffer to build line

float temperatureLightReduction = 0.0;
float voltageLightReduction = 0.0;

uint32_t status_previousMillis = 0;
uint32_t status_Interval = 500;           // interval at which to send status messages

float lowVoltage = 7.2;
float minVoltage = 7.0;

/* Battery reserve mode state. Thresholds are set per power source at
 * start-up; reserveVoltage == 0 disables the feature (DC source). */
float reserveVoltage = 0.0f;
float reserveReleaseVoltage = 0.0f;
uint8_t ReserveMode = 0;
uint8_t reserve_below = 0;
uint32_t reserve_belowSinceMillis = 0;

float LedPower = 0.0;          // output after all limits
float requestedPower = 0.0;    // what was asked for, before the limits
const float *LedPowerArray;
uint8_t LedPowerArrayLenght;
uint8_t arrayIndex = 0;

uint32_t settings_data_default[] = {2, 1, 1, 1, 1, 1};

float maxTemp = 75.0;

uint8_t LowBusVoltage = 0;
float cutOffVoltage= 7.0;

//Constants for the Indicator led breathing
uint16_t led_pulse_index = 0;
uint32_t led_pulse_previousMillis = 0;
uint16_t led_pulse_Interval = 10;

//Constants for the SOS signal
uint16_t SOS_pulse_index = 0;
uint32_t SOS_pulse_previousMillis = 0;
uint16_t SOS_pulse_Interval = 200;

uint8_t SOSmode = 0;

//Constants for the Low Voltage blink
uint16_t LowVoltageBlink_pulse_index = 0;
uint32_t LowVoltageBlink_previousMillis = 0;
uint16_t LowVoltageBlink_pulse_Interval = 100;


#define BUS_VOLTAGE_FACTOR 0.00488281084f
#define LED_CURRENT_FACTOR 29.7f

float Current_SetCurrentPercent = 0;

uint8_t shortPress=0;
uint8_t longPress=0;
uint8_t physicalShortPress=0;       // like shortPress, but never set by BLE commands

enum {CONFIRM_NONE, CONFIRM_OTA, CONFIRM_PAIR};
uint8_t confirm_pending = CONFIRM_NONE; // command waiting for the lamp's own button
uint32_t confirm_sinceMillis = 0;
uint8_t confirm_requests = 0;           // requests since the last confirmed one
uint32_t pair_id = 0;                   // phone waiting to be paired
volatile uint8_t ble_link_changed = 0;  // a phone connected or disconnected

uint8_t ble_configured = 0;             // BLE module setup verified
uint8_t ble_setup_pending = 0;          // set the module up when the light is off
uint8_t ble_setup_aborted = 0;          // the button was pressed during setup
uint8_t bootloader_generation = 1;      // 2: bootloader 4.6 or newer

uint8_t Pressed=0;
uint8_t Pressed_SOSmode=0;

uint16_t SHORT_PRESS_TIME = 800; // 800 milliseconds
uint16_t DEBOUNCE_PRESS_TIME = 60; // 60 milliseconds
uint16_t SOSMODE_PRESS_TIME = 4000;

uint32_t pressedTime  = 0;
uint32_t releasedTime = 0;
uint32_t pressDuration = 0;

uint8_t immediateStart = 0;
uint8_t remember_power = 0;
uint8_t remember_power_plus_one = 0;
uint8_t idle_blink_mode = 0;
uint8_t sos_enabled = 1;
uint32_t Flash_Rx_Data[6];
uint32_t Flash_Tx_Data[6];


static const uint16_t statusLedArr_pulse[230] = {0,26,52,78,105,131,157,184,210,236,263,289,315,342,368,394,421,447,473,
		500,500,473,447,421,394,368,342,315,289,263,236,210,184,157,131,105,78,52,26,
		0,0,42,84,126,168,210,252,294,336,378,421,463,505,547,589,631,673,715,757,
		800,800,786,772,759,745,732,719,706,693,680,668,655,643,630,618,606,594,582,571,
		559,548,536,525,514,503,492,481,471,460,450,439,429,419,409,399,390,380,371,361,
		352,343,334,325,316,308,299,291,283,275,267,259,251,243,236,228,221,214,207,200,
		193,186,179,173,167,160,154,148,142,136,131,125,120,115,109,104,99,95,90,85,
		81,76,72,68,64,60,56,53,49,46,43,39,36,33,31,28,25,23,20,18,
		16,14,12,11,9,7,6,5,4,3,2,1,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0};

	/* Created By Python3 script:
	import matplotlib.pyplot as plt
	import numpy as np

	ramplength = 20
	arr = np.array([])
	arr = np.append(arr, np.linspace(0, 500, num=ramplength))
	arr = np.append(arr, np.linspace(500, 0, num=ramplength))
	arr = np.append(arr, np.linspace(0, 800, num=ramplength))
	x = np.linspace(0, 120, num=120)
	xx = np.array([0,60,120])
	yy = np.array([800,190,0])
	plt.plot(xx+ramplength*3,yy,'r*-')
	z = np.polyfit(xx, yy, 2)
	y = np.polyval(z, x)
	arr = np.append(arr, y)
	arr = np.append(arr, np.linspace(0, 0, num=50))
	plt.plot(arr)
	plt.grid(True)
	plt.show()
	for i,j in enumerate(arr):
		if i > 0:
			print(",", end='')
		if((i+1)%20 == 0):
			print('')
		print("%d" % j, end='')

	print("\n\nArray length: ")
	print(len(arr))
	*/

static const uint16_t statusLedArr_breath[600] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,2,2,3,
		4,4,5,6,7,8,9,10,11,12,13,14,16,17,18,20,21,23,24,26,27,
		29,31,33,34,36,38,40,42,44,47,49,51,53,56,58,60,63,65,68,71,73,
		76,79,82,84,87,90,93,96,99,103,106,109,112,116,119,123,126,130,133,137,141,
		144,148,152,156,160,164,168,172,176,180,185,189,193,198,202,206,211,216,220,225,230,
		234,239,244,249,254,259,264,269,274,279,285,290,295,301,306,312,317,323,329,334,340,
		346,352,358,363,369,375,382,388,394,400,406,413,419,426,432,439,445,452,458,465,472,
		479,486,493,500,499,503,507,511,514,518,521,524,527,529,532,534,536,538,540,542,543,
		545,546,547,548,548,549,549,549,549,549,549,548,548,547,546,545,543,542,540,538,536,
		534,532,529,527,524,521,518,514,511,507,503,500,500,495,491,487,483,479,475,471,467,
		463,459,455,452,448,444,440,436,432,428,425,421,417,413,410,406,402,399,395,391,388,
		384,380,377,373,370,366,363,359,356,352,349,346,342,339,335,332,329,325,322,319,316,
		312,309,306,303,299,296,293,290,287,284,281,278,275,272,269,266,263,260,257,254,251,
		248,245,242,239,236,234,231,228,225,223,220,217,214,212,209,206,204,201,199,196,193,
		191,188,186,183,181,178,176,174,171,169,166,164,162,159,157,155,152,150,148,146,143,
		141,139,137,135,133,131,128,126,124,122,120,118,116,114,112,110,109,107,105,103,101,
		99,97,96,94,92,90,88,87,85,83,82,80,78,77,75,74,72,70,69,67,66,
		64,63,61,60,59,57,56,54,53,52,50,49,48,47,45,44,43,42,40,39,38,
		37,36,35,34,33,32,31,30,29,28,27,26,25,24,23,22,21,20,19,19,18,
		17,16,16,15,14,13,13,12,11,11,10,10,9,8,8,7,7,6,6,5,5,
		5,4,4,3,3,3,2,2,2,1,1,1,1,1,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0};

	/* Created By Python3 script:
	import matplotlib.pyplot as plt
	import numpy as np

	ramplength = 100
	arr = np.array([])
	arr = np.append(arr, np.linspace(0, 300, num=ramplength))
	x = np.linspace(0, 150, num=150)
	xx = np.array([0,60,150])
	yy = np.array([300,150,0])
	plt.plot(xx+ramplength,yy,'r*--')
	z = np.polyfit(xx, yy, 2)
	y = np.polyval(z, x)

	arr = np.append(arr, y)
	arr = np.append(arr, np.linspace(0, 0, num=150))
	plt.plot(arr)
	plt.grid(True)
	plt.show()
	for i,j in enumerate(arr):
		if i > 0:
			print(",", end='')
		if((i+1)%20 == 0):
			print('')
		print("%d" % j, end='')

	print("\n\nArray length: ")
	print(len(arr))
	*/

/* "SOS" in Morse units: dot 1, dash 3, gap inside a letter 1, between letters 3,
 * before the repeat 7. */
static const uint8_t SOS_morse[] = {
	1,0,1,0,1,             0,0,0,
	1,1,1,0,1,1,1,0,1,1,1, 0,0,0,
	1,0,1,0,1,             0,0,0,0,0,0,0};

typedef enum {
    ST_IDLE,
	ST_RUN,
} mainstates;
mainstates activeState = ST_IDLE;

/* Settings menu layout. Each top-level menu has a number of selectable
 * options and a location in the settings array (Flash_Rx_Data) where the
 * chosen option number is stored. See the menu description in the file
 * header for what the options mean. */
typedef struct {
	uint8_t option_count;   // number of options in the sub-menu (0 = no sub-menu)
	uint8_t settings_index; // index in the settings array where the choice is stored
} SettingsMenuDef;

#define SETTINGS_MENU_COUNT 7
#define SETTINGS_FACTORY_RESET_MENU 5   // 0-based index of the factory reset menu
#define SETTINGS_ITEM_INTERVAL 2000     // ms between presented menu items

static const SettingsMenuDef settings_menus[SETTINGS_MENU_COUNT] = {
	{7, 0}, // Menu 1: Power modes
	{4, 1}, // Menu 2: Power source
	{2, 2}, // Menu 3: Start-up sequence
	{3, 3}, // Menu 4: Remember last power setting
	{3, 4}, // Menu 5: Idle indicator LED
	{2, 5}, // Menu 6: Factory reset (YES/NO)
	{0, 0}, // Menu 7: Version info (no sub-menu)
};


#define ADC1_BUF_LEN 80
uint16_t adc1_buf[ADC1_BUF_LEN];

struct sensor_values_struct {
	float pcbTemperature;
	float busVoltage;
	float esitmatedBusCurrent;
	float batteryVoltage;
	uint8_t buttonState;
	uint8_t last_buttonState;

};
struct sensor_values_struct sensor_values  = { .pcbTemperature = 20,
        									.busVoltage = 20,
											.esitmatedBusCurrent = 0,
											.batteryVoltage = 20,
											.buttonState = 0,
											.last_buttonState = 0};

FilterTypeDef temperature_filterStruct;
FilterTypeDef voltage_filterStruct;
FilterTypeDef button_filterStruct;

/* Thermal regulator state. The integrator is the steady-state power
 * ceiling in percent; it starts at 100 (no limit) and is pulled down by
 * the PI controller when the PCB runs above maxTemp. */
float thermal_integrator = 100.0f;
uint32_t thermal_previousMillis = 0;
uint16_t temp_read_failures = 0;  // consecutive failed TMP1075 reads

/* Health log, persisted in its own flash page. All fields are 32-bit so
 * the struct maps directly onto the word-based flash routines. */
typedef struct {
	uint32_t magic;
	uint32_t boot_count;           // number of power-ups
	uint32_t on_minutes;           // accumulated time with the main LEDs on
	int32_t  max_temperature_dC;   // highest PCB temperature seen, in 0.1 degC
	uint32_t min_voltage_mV;       // lowest bus voltage seen while running
	uint32_t thermal_dim_events;   // times the thermal limiter engaged
	uint32_t low_voltage_events;   // times low-voltage reduction engaged
	uint32_t crc;                  // over all preceding fields
} HealthLog;
#define HEALTH_WORDS (sizeof(HealthLog)/4)

HealthLog health;
uint8_t health_dirty = 0;              // unsaved record/event changes
uint32_t health_lastSaveMillis = 0;
uint32_t health_run_ms = 0;            // run time not yet counted into on_minutes
uint32_t health_saved_minutes = 0;     // on_minutes at the last flash save

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_ADC1_Init(void);
static void MX_DAC3_Init(void);
static void MX_OPAMP1_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_CRC_Init(void);
static void MX_TIM3_Init(void);
static void MX_I2C2_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
void debugPrintln(UART_HandleTypeDef *huart, char _out[]);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* ------------------------- Watchdog ------------------------- */

/* Start the independent watchdog (~8.2 s timeout). It cannot be stopped
 * again; every loop that can run longer than the timeout must call
 * WATCHDOG_KICK(). Frozen while halted by a debugger. */
void watchdog_start(void){
	DBGMCU->APB1FZR1 |= DBGMCU_APB1FZR1_DBG_IWDG_STOP;
	IWDG->KR = 0x0000CCCCU;  // start the watchdog
	IWDG->KR = 0x00005555U;  // enable register access
	IWDG->PR = 4;            // prescaler LSI/64
	IWDG->RLR = 0x0FFF;      // full reload: ~8.2 s at 32 kHz LSI
	while (IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)){}
	WATCHDOG_KICK();
}

/* -------------------- Bootloader entry ---------------------- */

static void backup_access_enable(void){
	__HAL_RCC_PWR_CLK_ENABLE();
	HAL_PWR_EnableBkUpAccess();
	__HAL_RCC_RTCAPB_CLK_ENABLE();
}

/* Request an OTA update: set the request magic in backup register 0 and reset.
 * The resident bootloader runs first on the next boot, sees the magic and enters
 * OTA-receive mode. The backup register survives this soft reset. */
void request_ota_update(void){
	backup_access_enable();
	TAMP->BKP0R = OTA_REQUEST_MAGIC;
	NVIC_SystemReset();
}

/* Tell the bootloader this boot succeeded, so a genuine boot loop (a CRC-valid
 * but broken image) is still distinguishable from a normal restart. */
void clear_boot_attempts(void){
	backup_access_enable();
	(&TAMP->BKP0R)[BKP_BOOT_ATTEMPTS_IDX] = 0;
}

/* ------------------------- Pairing -------------------------- */

/* Fill data from the hardware random generator. Returns 0 if it does not work;
 * data must not be used then. The generator only runs during the call. */
static uint8_t random_bytes_once(uint8_t *data, uint32_t length){
	uint8_t ok = 1;
	uint32_t previous = 0;
	uint32_t start = HAL_GetTick();

	__HAL_RCC_HSI48_ENABLE();
	while (!(RCC->CRRCR & RCC_CRRCR_HSI48RDY)){
		if (HAL_GetTick() - start > 10){
			__HAL_RCC_HSI48_DISABLE();
			return 0;
		}
	}
	__HAL_RCC_RNG_CONFIG(RCC_RNGCLKSOURCE_HSI48);
	__HAL_RCC_RNG_CLK_ENABLE();
	RNG->SR = 0;
	RNG->CR = RNG_CR_RNGEN;

	// The first word only primes the check that the output keeps changing
	for (uint32_t i = 0; ok && i < 1 + (length + 3)/4; i++){
		start = HAL_GetTick();
		while (!(RNG->SR & RNG_SR_DRDY) && HAL_GetTick() - start <= 10){}
		uint32_t status = RNG->SR;
		uint32_t word = RNG->DR;
		if (!(status & RNG_SR_DRDY) || word == 0 || word == previous
				|| (status & (RNG_SR_SECS | RNG_SR_CECS | RNG_SR_SEIS | RNG_SR_CEIS))){
			ok = 0;
		}
		else if (i > 0){
			uint32_t offset = (i - 1)*4;
			uint32_t n = (length - offset < 4) ? length - offset : 4;
			memcpy(data + offset, &word, n);
		}
		previous = word;
	}

	RNG->CR = 0;
	__HAL_RCC_RNG_CLK_DISABLE();
	__HAL_RCC_HSI48_DISABLE();
	return ok;
}

uint8_t random_bytes(uint8_t *data, uint32_t length){
	for (int i = 0; i < 3; i++){ // a noise source error can be temporary
		if (random_bytes_once(data, length)){
			return 1;
		}
	}
	return 0;
}

void nonce_create(void){
	uint8_t nonce[8];
	if (random_bytes(nonce, sizeof(nonce))){
		auth_set_nonce(nonce);
	}
}

/* Start waiting for the lamp's button. Returns 0 if there were too many
 * unconfirmed requests. A window that is already open is not extended. */
uint8_t confirm_start(uint8_t what){
	if (confirm_pending == what){
		return 1;
	}
	if (confirm_requests >= CONFIRM_MAX_REQUESTS){
		if (HAL_GetTick() - confirm_sinceMillis < CONFIRM_LOCKOUT_MS){
			return 0;
		}
		confirm_requests = 0;
	}
	confirm_requests++;
	confirm_pending = what;
	confirm_sinceMillis = HAL_GetTick();
	return 1;
}

/* Write the whole boot page: flags and paired phones. If power is lost during
 * the write, the next start sees a first boot: valid settings are kept, the BLE
 * module is set up again and the phones must be paired again. Returns 0 if
 * writing failed. */
uint8_t boot_page_save(void){
	uint32_t page[BOOT_FLAG_WORDS + AUTH_TABLE_WORDS];
	page[0] = FIRST_BOOT_MAGIC;
	page[1] = ble_configured ? BLE_SETUP_DONE_MAGIC : 0x00000000;
	memcpy(page + BOOT_FLAG_WORDS, auth_table(), sizeof(AuthTable));
	return Flash_Write_Data(FLASH_USER_FIRST_START_ADDR, page, BOOT_FLAG_WORDS + AUTH_TABLE_WORDS) == 0;
}

void pairing_load(void){
	AuthTable stored;
	Flash_Read_Data(FLASH_USER_PAIRING_ADDR, (uint32_t *)&stored, AUTH_TABLE_WORDS);
	auth_load(&stored);
}

/* The button confirmed the pairing: create a key, store it, then send it */
void pairing_complete(void){
	uint8_t key[AUTH_KEY_BYTES];
	char reply[AUTH_REPLY_MAX];
	int slot = auth_slot_for(pair_id);

	if (!random_bytes(key, sizeof(key))){
		debugPrintln(&huart1, "PAIRERR:RNG");
		return;
	}
	auth_set_key(slot, pair_id, key);
	boot_page_save();
	pairing_load(); // from now on use what flash really holds
	if (auth_find(pair_id) != slot || memcmp(auth_table()->slot[slot].key, key, sizeof(key)) != 0){
		debugPrintln(&huart1, "PAIRERR:SAVE");
		return;
	}
	if (ble_link_changed){ // somebody else may be connected now
		debugPrintln(&huart1, "PAIRERR:CANCEL");
		return;
	}
	auth_reply_paired(reply, slot);
	debugPrintln(&huart1, reply);
}

/* --------------------- Settings storage --------------------- */

/* The 6 setting words are stored followed by a CRC word. A CRC mismatch
 * (erased, corrupt or pre-CRC flash content) falls back to defaults. */
uint32_t settings_crc(uint32_t *data){
	return HAL_CRC_Calculate(&hcrc, data, SETTINGS_WORDS*4); // length in bytes
}

/* Valid option range for each settings word (see the file header). Word 5
 * (SOS gesture) also accepts 0: it was an unused placeholder before the
 * setting existed and reads back as 0 from settings saved by old firmware. */
static const uint32_t settings_option_max[SETTINGS_WORDS] = {7, 4, 2, 3, 3, 2};

uint8_t settings_values_valid(const uint32_t *data){
	for (int i = 0; i < SETTINGS_WORDS; i++){
		uint32_t min = (i == 5) ? 0 : 1;
		if (data[i] < min || data[i] > settings_option_max[i]){
			return 0;
		}
	}
	return 1;
}

/* A second copy lives behind the last power index in page 63. The two pages are
 * never written at the same time, so losing power while one is being written
 * leaves the other intact: the lamp must not forget its battery type. */
#define SETTINGS_BACKUP_ADDR (FLASH_USER_LAST_POWER_ADDR + 8) // word 0 is the last power index

/* Returns 1 and fills data when the copy at addr is intact, else 0 */
static uint8_t settings_read_copy(uint32_t addr, uint32_t *data){
	uint32_t block[SETTINGS_WORDS + 1];
	Flash_Read_Data(addr, block, SETTINGS_WORDS + 1);
	if (settings_crc(block) != block[SETTINGS_WORDS] || !settings_values_valid(block)){
		return 0;
	}
	memcpy(data, block, SETTINGS_WORDS*4);
	return 1;
}

/* Returns 1 and fills data when stored settings were found, else 0 */
uint8_t settings_load(uint32_t *data){
	return settings_read_copy(FLASH_USER_SETTINGS_ADDR, data) || settings_read_copy(SETTINGS_BACKUP_ADDR, data);
}

/* Write page 63: the last power index and the copy of the settings */
void lastPower_save(uint32_t index){
	uint32_t block[1 + SETTINGS_WORDS + 1];
	block[0] = index;
	if (settings_load(block + 1)){
		block[1 + SETTINGS_WORDS] = settings_crc(block + 1);
		Flash_Write_Data(FLASH_USER_LAST_POWER_ADDR, block, 1 + SETTINGS_WORDS + 1);
	}
	else{
		Flash_Write_Data(FLASH_USER_LAST_POWER_ADDR, block, 1);
	}
}

static uint8_t settings_copy_is(uint32_t addr, const uint32_t *data){
	uint32_t stored[SETTINGS_WORDS];
	return settings_read_copy(addr, stored) && memcmp(stored, data, sizeof(stored)) == 0;
}

/* Save both copies, each only if it changes, and check what flash now holds.
 * Returns 0 if saving failed; settings_load() then still finds the old ones. */
uint8_t settings_store(const uint32_t *data){
	if (!settings_copy_is(FLASH_USER_SETTINGS_ADDR, data)){
		uint32_t block[SETTINGS_WORDS + 1];
		memcpy(block, data, SETTINGS_WORDS*4);
		block[SETTINGS_WORDS] = settings_crc(block);
		Flash_Write_Data(FLASH_USER_SETTINGS_ADDR, block, SETTINGS_WORDS + 1);
		if (!settings_copy_is(FLASH_USER_SETTINGS_ADDR, data)){
			return 0;
		}
	}
	if (!settings_copy_is(SETTINGS_BACKUP_ADDR, data)){
		uint32_t index;
		Flash_Read_Data(FLASH_USER_LAST_POWER_ADDR, &index, 1);
		lastPower_save(index);
	}
	return 1;
}

/* Fill data with settings to use after the stored ones were lost. The defaults
 * assume a 3S pack, whose low thresholds would over-discharge a 4S pack: above
 * 13 V it cannot be 3S (12.6 V full), so use the 4S thresholds. */
void settings_fallback(uint32_t *data){
	memcpy(data, settings_data_default, SETTINGS_WORDS*4);
	if (sensor_values.batteryVoltage > 13.0f){
		data[1] = 2;
	}
}

/* Parse the comma separated value list of a __SET__ command. Returns 1 and
 * fills values[SETTINGS_WORDS] on success, 0 on any malformed input
 * (including trailing garbage after the last value). */
uint8_t settings_parse_list(const char *s, uint32_t *values){
	char *end;
	for (int i = 0; i < SETTINGS_WORDS; i++){
		values[i] = strtoul(s, &end, 10);
		if (end == s){ // no digits
			return 0;
		}
		s = end;
		if (i < SETTINGS_WORDS - 1){
			if (*s != ','){
				return 0;
			}
			s++;
		}
	}
	while (*s == ' '){
		s++;
	}
	return *s == '\0';
}

void ramp_LedPower(float to, uint32_t duration_ms); // defined below

/* Power mode tables (setting word 0). Must have static storage:
 * LedPowerArray keeps pointing at the selected table. */
static const float powerModeArray_1[5] = {5, 20, 50, 70, 100}; //100% is 90 W
static const float powerModeArray_2[3] = {5, 50, 100}; //Default
static const float powerModeArray_3[2] = {5, 100};
static const float powerModeArray_4[2] = {5, 70};
static const float powerModeArray_5[1] = {100};
static const float powerModeArray_6[1] = {50};
static const float powerModeArray_7[1] = {5};

/* Apply the settings in Flash_Rx_Data to the runtime state. Called at boot
 * and after a settings write over BLE, so everything here must be safe to
 * change while the lamp is running. Boot-only consequences (initial
 * ST_IDLE/ST_RUN state, restoring the last power step) stay in main(). */
void apply_settings(void){
	uint8_t was_running = (activeState == ST_RUN);

	switch (Flash_Rx_Data[0]){
		case 1:  LedPowerArray = powerModeArray_1; LedPowerArrayLenght = 5; break;
		case 3:  LedPowerArray = powerModeArray_3; LedPowerArrayLenght = 2; break;
		case 4:  LedPowerArray = powerModeArray_4; LedPowerArrayLenght = 2; break;
		case 5:  LedPowerArray = powerModeArray_5; LedPowerArrayLenght = 1; break;
		case 6:  LedPowerArray = powerModeArray_6; LedPowerArrayLenght = 1; break;
		case 7:  LedPowerArray = powerModeArray_7; LedPowerArrayLenght = 1; break;
		// Unknown or corrupt setting: fall back to the default power modes
		case 2:
		default: LedPowerArray = powerModeArray_2; LedPowerArrayLenght = 3; break;
	}
	if (arrayIndex >= LedPowerArrayLenght){
		// The current power step does not exist in the new power mode list
		arrayIndex = 0;
	}
	if (was_running && !SOSmode && LedPowerArray[arrayIndex] != requestedPower){
		// The brightness target changed while the light is on: ramp to it like
		// every other transition instead of stepping instantly (e.g. 5% -> 100%
		// would otherwise blind the rider).
		ramp_LedPower(LedPowerArray[arrayIndex], 400);
	}

	// Power source: dimming thresholds plus the reserve mode thresholds.
	// Dimming runs linearly from full power at lowVoltage to 5 % at minVoltage.
	// Reserve latches at ~2.9 V/cell under load and releases only at a
	// voltage an empty pack cannot rebound to (i.e. battery replaced).
	// minVoltage must not be below reserveVoltage: the reserve mode would cut
	// in half way down the dimming curve, as a sudden drop to 2 %.
	switch (Flash_Rx_Data[1]){
		case 2: // 4S Li-ion
			lowVoltage = 12.8;
			minVoltage = 11.6;
			reserveVoltage = 11.6;
			reserveReleaseVoltage = 14.2;
			break;
		case 3: // 12V lead acid
			lowVoltage = 11.5;
			minVoltage = 10.5;
			reserveVoltage = 10.5;
			reserveReleaseVoltage = 12.4;
			break;
		case 4: // DC source: no battery to protect
			lowVoltage = 7.1;
			minVoltage = 7;
			reserveVoltage = 0;
			reserveReleaseVoltage = 0;
			break;
		case 1: // 3S Li-ion
		default:
			lowVoltage = 9.6;
			minVoltage = 8.7;
			reserveVoltage = 8.7;
			reserveReleaseVoltage = 10.7;
			break;
	}

	/* A latched reserve mode belongs to the previous power source: with a new
	 * source it must be re-evaluated against the new thresholds (a source
	 * without reserve, i.e. DC, could otherwise never release the latch). If
	 * the battery really is empty the latch re-engages after the debounce. */
	static uint32_t applied_power_source = 0;
	if (Flash_Rx_Data[1] != applied_power_source){
		applied_power_source = Flash_Rx_Data[1];
		ReserveMode = 0;
		reserve_below = 0;
	}

	immediateStart = (Flash_Rx_Data[2] == 2);
	remember_power = (Flash_Rx_Data[3] == 2) || (Flash_Rx_Data[3] == 3);
	remember_power_plus_one = (Flash_Rx_Data[3] == 3);
	idle_blink_mode = Flash_Rx_Data[4];
	/* Disabling the gesture deliberately does not stop an already active SOS
	 * beacon: it is an emergency signal, a long press stops it. */
	sos_enabled = (Flash_Rx_Data[5] != 2); // 0 (pre-4.2 settings) means enabled
}

/* ----------------------- Health log ------------------------- */

void health_save(void){
	health.magic = HEALTH_MAGIC;
	health.crc = HAL_CRC_Calculate(&hcrc, (uint32_t *)&health, (HEALTH_WORDS - 1)*4);
	Flash_Write_Data(FLASH_USER_HEALTH_ADDR, (uint32_t *)&health, HEALTH_WORDS);
	health_dirty = 0;
	health_saved_minutes = health.on_minutes;
	health_lastSaveMillis = HAL_GetTick();
}

void health_load(void){
	Flash_Read_Data(FLASH_USER_HEALTH_ADDR, (uint32_t *)&health, HEALTH_WORDS);
	uint32_t crc = HAL_CRC_Calculate(&hcrc, (uint32_t *)&health, (HEALTH_WORDS - 1)*4);
	if (health.magic != HEALTH_MAGIC || health.crc != crc){
		// New device or corrupt log: start over
		memset(&health, 0, sizeof(health));
		health.max_temperature_dC = -400; // -40.0 degC
		health.min_voltage_mV = 99000;    // "no reading yet"
	}
	// Without this the 30-minute rule in health_task fires on every power-up
	health_saved_minutes = health.on_minutes;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart){
    static uint16_t rx_index = 0;

    if (huart->Instance == USART1){
        char rx = byte;

        // Re-arm interrupt ASAP
        HAL_UART_Receive_IT(&huart1, &byte, 1);

        if (rx == '\n' || rx == '\r'){
            if (rx_index > 0){
                if (!line_valid){ // main loop is done with the previous line
                    memcpy(line_buffer, rx_buffer, rx_index);
                    line_buffer[rx_index] = '\0';

                    line_valid = 1;   // signal main loop, which also echoes the line on huart2
                }
                // else: previous line not consumed yet - drop this one
                // instead of tearing the buffer mid-parse

                rx_index = 0;     // reset buffer
            }
        }
        else if (rx >= 0x20 && rx <= 0x7E){
            // Printable characters only. After a refused __OTA__ the phone still
            // sends binary PING frames; their NUL bytes would hide the next
            // command from strstr.
            if (rx_index == LINEMAX - 1){
                // Full: drop the oldest characters. The RN4871 sends its status
                // strings (%CONNECT..%, %CONN_PARAM..%) without a line end, so
                // they pile up in front of the next command. Commands are
                // searched with strstr: leading garbage is harmless, but
                // restarting the buffer here would cut a command in two.
                memmove(rx_buffer, rx_buffer + LINE_DROP, LINEMAX - 1 - LINE_DROP);
                rx_index -= LINE_DROP;
            }
            rx_buffer[rx_index++] = rx;

            // Another phone may be on the link now: see confirm_pending. A phone
            // can fake these strings, but gains nothing by it.
            if ((rx == '%' && rx_index >= 12 && memcmp(rx_buffer + rx_index - 12, "%DISCONNECT%", 12) == 0)
                || (rx == ',' && rx_index >= 9 && memcmp(rx_buffer + rx_index - 9, "%CONNECT,", 9) == 0)){
                ble_link_changed = 1;
            }
        }
    }
}

/* Any UART error (framing, noise, overrun - e.g. bytes arriving while a
 * flash erase stalls the CPU) makes HAL abort the interrupt reception,
 * and nothing re-arms it: all BLE commands including __OTA__ would be
 * dead until a power cycle. Re-arm reception here. */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart){
	if (huart->Instance == USART1){
		HAL_UART_Receive_IT(&huart1, &byte, 1);
	}
}

/* Function to clamp d between the limits min and max */
float clamp(float d, float min, float max) {
    if (d < min) return min;
    if (d > max) return max;
    return d;
}

//This sets the DAC with a OPAMP follower to the desired CTRL voltage for the LT3741
void SetDAC(float setCurrentPercent){
	Current_SetCurrentPercent = clamp(setCurrentPercent, 0.0f, 100.0f);
	HAL_DAC_SetValue(&hdac3, DAC_CHANNEL_1, DAC_ALIGN_12B_R, (Current_SetCurrentPercent*LED_CURRENT_FACTOR)); // the compensation value to get 90W at 100%
}

//Control the ENABLE signal to LT3741
void EnableLedArray(int i){
	if(i){
		HAL_GPIO_WritePin(ENABLE_GPIO_Port, ENABLE_Pin, GPIO_PIN_SET);
	}
	else{
		HAL_GPIO_WritePin(ENABLE_GPIO_Port, ENABLE_Pin, GPIO_PIN_RESET);
	}
}

//Status led PWM (range: 0-1000)
void SetStatusLED(int i){
	__HAL_TIM_SetCompare(&htim3, TIM_CHANNEL_2, i);
}

//Low voltage warning: status LED alternates bright/dim every 100 ms
void lowVoltageWarningBlink(void){
	if(HAL_GetTick() - LowVoltageBlink_previousMillis >= LowVoltageBlink_pulse_Interval){
		if(LowVoltageBlink_pulse_index){
			SetStatusLED(1000);
			LowVoltageBlink_pulse_index = 0;
		}
		else{
			SetStatusLED(300);
			LowVoltageBlink_pulse_index = 1;
		}
		LowVoltageBlink_previousMillis = HAL_GetTick();
	}
}

float powerReduction(float powerRequest){
	//CHECK IF CURRENT SHOULD BE REDUCED DUE TO TEMPERATURE
	//PI controller: the integrator settles on the power ceiling that holds
	//the PCB at maxTemp. Below maxTemp the ceiling saturates at 100 % and
	//nothing is reduced.
	uint32_t now = HAL_GetTick();
	float error = maxTemp - sensor_values.pcbTemperature; // positive = below target
	float dt = (now - thermal_previousMillis)/1000.0f;
	if (dt >= 0.1f){
		// powerReduction is not called while idle, so dt can span a whole
		// idle period. Integrate at most 1 s of it: otherwise a stale dt
		// multiplied by the momentary error slams the integrator to a rail
		// and the learned steady-state ceiling is lost.
		if (dt > 1.0f){
			dt = 1.0f;
		}
		if (temp_read_failures < TEMP_SENSOR_FAULT_LIMIT){
			thermal_integrator = clamp(thermal_integrator + THERMAL_KI*error*dt, 0.0f, 100.0f);
		}
		thermal_previousMillis = now;
	}
	float thermalFloor = clamp(THERMAL_CUTOFF_TEMP - sensor_values.pcbTemperature, 0.0f, THERMAL_FLOOR);
	if (temp_read_failures >= TEMP_SENSOR_FAULT_LIMIT){
		thermalFloor = THERMAL_FLOOR; // the last reading says nothing any more: do not stay dark on it
	}
	float thermalCeiling = clamp(thermal_integrator + THERMAL_KP*error, thermalFloor, 100.0f);

	// With a dead temperature sensor the reading is frozen and the
	// protection is blind: allow only a safe power level.
	if (temp_read_failures >= TEMP_SENSOR_FAULT_LIMIT && thermalCeiling > TEMP_FAULT_POWER_CEILING){
		thermalCeiling = TEMP_FAULT_POWER_CEILING;
	}

	if (thermalCeiling < powerRequest){
		temperatureLightReduction = powerRequest - thermalCeiling;
	}
	else{
		temperatureLightReduction = 0.0;
	}

	// Count limiter engagements in the health log (edge triggered)
	static uint8_t thermal_was_limiting = 0;
	if (temperatureLightReduction > 0.0f && !thermal_was_limiting){
		health.thermal_dim_events++;
		health_dirty = 1;
	}
	thermal_was_limiting = (temperatureLightReduction > 0.0f);

	//CHECK IF CURRENT SHOULD BE REDUCED DUE TO LOW VOLTAGE
	if (sensor_values.batteryVoltage < lowVoltage && powerRequest > 5){
		voltageLightReduction = (powerRequest-5)*((lowVoltage-sensor_values.batteryVoltage)/(lowVoltage-minVoltage));
		if ((powerRequest - voltageLightReduction) < 5){
			voltageLightReduction = powerRequest - 5;
		}
	}
	else{
		voltageLightReduction = 0.0;
	}

	static uint8_t lv_was_active = 0;
	uint8_t lv_active = (sensor_values.batteryVoltage < lowVoltage) || (sensor_values.busVoltage < cutOffVoltage);
	if (lv_active && !lv_was_active){
		health.low_voltage_events++;
		health_dirty = 1;
	}
	lv_was_active = lv_active;

	//HARD LOW BUS VOLTAGE CUTOFF. Evaluated unconditionally so that no other
	//branch can bypass it. Latched until the bus recovers 0.5 V above the
	//cutoff (an unloaded battery rebounds once the load is removed).
	if (sensor_values.busVoltage <= cutOffVoltage){
		LowBusVoltage = 1;
	}
	else if (sensor_values.busVoltage > cutOffVoltage + 0.5f){
		LowBusVoltage = 0;
	}
	if (LowBusVoltage){
		lowVoltageWarningBlink();
		LedPower = 0;
		return LedPower;
	}

	//BATTERY RESERVE ("get home") MODE. See the defines for the concept.
	//The entry step is made deliberately noticeable (two quick dips), in
	//contrast to the thermal limiter which is meant to be invisible.
	if (reserveVoltage > 0.0f){
		if (!ReserveMode){
			if (sensor_values.batteryVoltage < reserveVoltage){
				if (!reserve_below){
					reserve_below = 1;
					reserve_belowSinceMillis = now;
				}
				else if (now - reserve_belowSinceMillis >= RESERVE_DEBOUNCE_MS){
					ReserveMode = 1;
					for (int d = 0; d < 2; d++){
						WATCHDOG_KICK();
						SetDAC(0);
						HAL_Delay(120);
						SetDAC(RESERVE_POWER);
						HAL_Delay(120);
					}
				}
			}
			else{
				reserve_below = 0;
			}
		}
		else if (sensor_values.batteryVoltage > reserveReleaseVoltage){
			//Far above the empty threshold: the battery was replaced
			ReserveMode = 0;
			reserve_below = 0;
		}
	}
	if (ReserveMode){
		lowVoltageWarningBlink();
		LedPower = (powerRequest > RESERVE_POWER) ? RESERVE_POWER : powerRequest;
		return LedPower;
	}

	if((temperatureLightReduction > 0.0f) || (sensor_values.batteryVoltage < lowVoltage)){
		if(temperatureLightReduction > voltageLightReduction){
			if (temp_read_failures >= TEMP_SENSOR_FAULT_LIMIT){
				//Rapid blink: temperature sensor fault
				SetStatusLED(((HAL_GetTick()/150) & 1) ? 1000 : 0);
			}
			else{
				SetStatusLED(1000);
			}
			LedPower=powerRequest-temperatureLightReduction;
		}
		else{
			lowVoltageWarningBlink();
			LedPower=powerRequest-voltageLightReduction;
		}
	}
	else{
		SetStatusLED(0);
    	LedPower = powerRequest;
	}

	return LedPower;
}

void GetSensorData(void); // defined below

/* Smoothly ramp the LED power from the last requested level to a new one over
 * duration_ms. The ramp is linear in perceived lightness (CIE: perception ~
 * cube root of output), so the transition looks even to the eye instead of
 * front-loaded. The sensors are read and every step passes through
 * powerReduction, so the thermal, low-voltage and sensor-fault limits stay in
 * force; a button press during the ramp is handled after it. */
void ramp_LedPower(float to, uint32_t duration_ms){
	float lightness_from = cbrtf(requestedPower);
	float lightness_to = cbrtf(to);
	uint32_t start = HAL_GetTick();
	uint32_t elapsed = (requestedPower == to) ? duration_ms : 0;

	requestedPower = to;
	while (elapsed < duration_ms){
		WATCHDOG_KICK();
		GetSensorData();
		float lightness = lightness_from + (lightness_to - lightness_from)*((float)elapsed/(float)duration_ms);
		SetDAC(powerReduction(lightness*lightness*lightness));
		__WFI(); // until the next millisecond at the latest
		elapsed = HAL_GetTick() - start;
	}
	SetDAC(powerReduction(to));
}

//Returns the average of 40 n'th reading in the adc1_buf vector
float get_mean_ADC_reading(uint8_t index){
	float ADC_filter_Mean = 0;
	for(int n=index;n<80;n=n+2){
		ADC_filter_Mean += adc1_buf[n];
	}
	return ADC_filter_Mean/40.0f;
}

//Updates the PCB temperature in deg C. A failed I2C read is discarded so the
//error value never enters the moving average; the last good value is kept.
//Consecutive failures are counted: a permanently dead sensor would freeze
//the reading and blind the over-temperature protection, so powerReduction
//limits the power once the failure count reaches TEMP_SENSOR_FAULT_LIMIT.
void get_PCBTemp(){
	static uint32_t previousMillis = 0;
	static uint8_t good_reads = 0;
	uint8_t faulty = (temp_read_failures >= TEMP_SENSOR_FAULT_LIMIT);

	if (HAL_GetTick() - previousMillis < ((faulty && good_reads == 0) ? TEMP_RETRY_INTERVAL_MS : TEMP_READ_INTERVAL_MS)){
		return;
	}
	float temperature = TMP1075_Read_Temperature(&hi2c2);
	previousMillis = HAL_GetTick();

	if (temperature > TMP1075_READ_ERROR + 1.0f){
		sensor_values.pcbTemperature = Moving_Average_Compute(temperature, &temperature_filterStruct);
		if (!faulty || ++good_reads >= TEMP_SENSOR_GOOD_READS){
			temp_read_failures = 0;
			good_reads = 0;
		}
	}
	else{
		good_reads = 0;
		if (!faulty){
			temp_read_failures++;
		}
	}
}

void get_BusAndBatteryVoltage(){
	// Get the DC voltage, reduce by voltage drop (approx 0.4 V at full power)
	//Index 1 is bus Voltage
	sensor_values.busVoltage = Moving_Average_Compute(get_mean_ADC_reading(1), &voltage_filterStruct)*BUS_VOLTAGE_FACTOR;
	// No current flows while the LED driver is disabled (e.g. between SOS flashes)
	float currentPercent = (HAL_GPIO_ReadPin(ENABLE_GPIO_Port, ENABLE_Pin) == GPIO_PIN_SET) ? Current_SetCurrentPercent : 0.0f;
	sensor_values.esitmatedBusCurrent = (currentPercent*0.9f)/sensor_values.busVoltage;
	sensor_values.batteryVoltage = sensor_values.busVoltage + sensor_values.esitmatedBusCurrent*0.06f;
}

void get_HallButtonState(){
	//Index 0 is Hall Button state
	float button = Moving_Average_Compute(get_mean_ADC_reading(0), &button_filterStruct);
	if (button < 2000){
		sensor_values.buttonState = 0;
		HAL_GPIO_WritePin(GPIOA, RED_LED_Pin, RESET);
	}
	else{
		sensor_values.buttonState = 1;
		HAL_GPIO_WritePin(GPIOA, RED_LED_Pin, SET);
	}
}

/* Fill the filters with real readings, so that they are right from the start */
void sensors_init(void){
	Moving_Average_Init(&temperature_filterStruct, 10);
	Moving_Average_Init(&voltage_filterStruct, 20);
	Moving_Average_Init(&button_filterStruct, 10);

	temp_read_failures = TEMP_SENSOR_FAULT_LIMIT;
	for (int i = 0; i < 3 && temp_read_failures > 0; i++){
		float temperature = TMP1075_Read_Temperature(&hi2c2);
		if (temperature > TMP1075_READ_ERROR + 1.0f){
			sensor_values.pcbTemperature = temperature;
			temp_read_failures = 0;
		}
	}
	Moving_Average_Set_Value(sensor_values.pcbTemperature, &temperature_filterStruct);
	Moving_Average_Set_Value(get_mean_ADC_reading(1), &voltage_filterStruct);
	Moving_Average_Set_Value(get_mean_ADC_reading(0), &button_filterStruct);
	get_BusAndBatteryVoltage();
	get_HallButtonState();
}

void blink_mainLED(uint32_t blink_number, uint32_t pulse_on_length, uint32_t pulse_off_length, float power){
	SetDAC(powerReduction(power));
	for(int i=0;i<blink_number;i++){
		WATCHDOG_KICK();
		EnableLedArray(1);
		HAL_Delay(pulse_on_length);
		EnableLedArray(0);
		HAL_Delay(pulse_off_length);
	}
	SetDAC(0);
}

void blink_statusLED(uint32_t blink_number, uint32_t blinkspeed){
	for(int i=0;i<blink_number;i++){
		WATCHDOG_KICK();
		SetStatusLED(1000);
		HAL_Delay(20);
		SetStatusLED(0);
		HAL_Delay(blinkspeed);
	}
}

void get_ButtonStatus(){
	get_HallButtonState();
	// CHECK IF BUTTON IS PRESSED
	if(!sensor_values.last_buttonState  && sensor_values.buttonState) {       // button is pressed
    pressedTime = HAL_GetTick();
  	Pressed = 1;
  	Pressed_SOSmode = 1;
	}

	// CHECK IF BUTTON IS RELEASED
	else if(sensor_values.last_buttonState && !sensor_values.buttonState) { // button is released
		releasedTime = HAL_GetTick();
		pressDuration = releasedTime - pressedTime;
		Pressed = 0;
		Pressed_SOSmode = 0;
		if(pressDuration < SHORT_PRESS_TIME && pressDuration > DEBOUNCE_PRESS_TIME){
			shortPress = 1;
			physicalShortPress = 1;
		}
	}

	// CHECK IF BUTTON IS longPressed
	if (Pressed && (HAL_GetTick() - pressedTime) >= SHORT_PRESS_TIME ){
		longPress = 1;
		Pressed = 0;
	}

	// 4 s hold starts SOS whether the light was on or off: the long press at
	// 800 ms has toggled it by now, and ST_IDLE switches to ST_RUN for SOS.
	if(sos_enabled && Pressed_SOSmode && ((HAL_GetTick() - pressedTime) >= SOSMODE_PRESS_TIME)){
		SOSmode=1;
		SOS_pulse_index = 0;
		Pressed_SOSmode = 0;
	}

  // save the the last state
  sensor_values.last_buttonState = sensor_values.buttonState;

}

/* Blink the number of the presented menu item on the status LED and restart
 * the item presentation timer. */
void settings_present_item(uint8_t item_number){
	blink_statusLED(item_number, 300);
	status_previousMillis = HAL_GetTick();
}

/* Programming mode. Entered by holding the button while plugging in power.
 *
 * Navigation (see the menu table in the file header):
 *  - The status LED presents the current item by blinking its number.
 *    Every 2 s the menu advances to the next item (wrapping around).
 *  - Short press selects the presented item:
 *      * Top menu: the main LEDs confirm with the menu number and the
 *        sub-menu is entered. Menu 7 blinks the firmware version instead.
 *      * Sub-menu: the choice is stored in the pending settings (RAM), the
 *        main LEDs confirm with the option number and the top menu restarts.
 *  - Long press writes the pending settings to flash and exits.
 *  - Factory reset (menu 6, option 1 = YES) writes the default settings to
 *    flash, removes all paired phones and exits immediately. Option 2 = NO stores 0 and returns to the
 *    top menu.
 */
void run_settings_menu(){
	uint8_t menu = 0;       // current top-menu item (0-based)
	uint8_t option = 0;     // current sub-menu option (0-based)
	uint8_t in_submenu = 0;
	uint8_t end_settings = 0;

	blink_statusLED(10,50); // 10 rapid flashes: programming mode entered
	HAL_Delay(1000);
	settings_present_item(1);

	// The button may still be held from power-on. Sync the edge detector so
	// the hold is not re-detected as a fresh press, which would select the
	// presented item or (after 800 ms) instantly save and exit.
	get_HallButtonState();
	sensor_values.last_buttonState = sensor_values.buttonState;
	Pressed = 0;
	Pressed_SOSmode = 0;
	shortPress = 0;
	longPress = 0;

	while (!end_settings){

		WATCHDOG_KICK();
		get_ButtonStatus();

		if (shortPress){
			shortPress = 0;

			if (!in_submenu){
				// Confirm the chosen menu with the main LEDs
				blink_mainLED(menu + 1, 20, 300, 5);

				if (settings_menus[menu].option_count == 0){
					// Menu 7: blink firmware version, then restart the top menu
					HAL_Delay(300);
					blink_statusLED(major_version,300);
					HAL_Delay(600);
					blink_statusLED(minor_version,300);
					HAL_Delay(300);
					menu = 0;
				}
				else{
					in_submenu = 1;
					option = 0;
				}
				settings_present_item(1);
			}
			else if (menu == SETTINGS_FACTORY_RESET_MENU && option == 0){
				// Factory reset YES: write defaults to flash and exit
				end_settings = 1;
				uint8_t saved = settings_store(settings_data_default);
				auth_clear();
				saved = boot_page_save() && saved;
				if (saved){
					blink_statusLED(20,50); // 20 rapid flashes as confirmation
				}
				else{
					blink_statusLED(3,600); // 3 slow blinks: saving failed
				}
			}
			else{
				// Store the choice in the pending settings. Factory reset NO
				// stores nothing: its settings word holds the SOS gesture
				// setting (changed from the app), which must survive.
				if (menu != SETTINGS_FACTORY_RESET_MENU){
					Flash_Rx_Data[settings_menus[menu].settings_index] = option + 1;
					// Confirm the choice with the main LEDs
					blink_mainLED(option + 1, 20, 300, 5);
				}
				in_submenu = 0;
				menu = 0;
				settings_present_item(1);
			}
		}

		// Present the next item when the current one has been shown long enough
		if (!end_settings && HAL_GetTick() - status_previousMillis >= SETTINGS_ITEM_INTERVAL){
			if (!in_submenu){
				menu = (menu + 1) % SETTINGS_MENU_COUNT;
				settings_present_item(menu + 1);
			}
			else{
				option = (option + 1) % settings_menus[menu].option_count;
				settings_present_item(option + 1);
			}
		}

		// Long press: write the pending settings to flash and exit
		if (longPress){
			longPress = 0;
			end_settings = 1;
			if (settings_store(Flash_Rx_Data)){
				blink_statusLED(10,50); // 10 rapid flashes: leaving programming mode
			}
			else{
				blink_statusLED(3,600); // 3 slow blinks: saving failed
			}
		}
	}

	// The exit press may still be held: it must not go on to start SOS mode
	Pressed = 0;
	Pressed_SOSmode = 0;
}

void AnimateIdleLED(){
	// Update Indicator led
	if(HAL_GetTick() - led_pulse_previousMillis >= led_pulse_Interval){

		if(idle_blink_mode == 1){ //Pulse mode
			if(led_pulse_index>=230){
				led_pulse_index=0;
			}
			SetStatusLED(statusLedArr_pulse[led_pulse_index]);
		}
		else if(idle_blink_mode == 2){ //Breath mode
			if(led_pulse_index>=600){
				led_pulse_index=0;
			}
			SetStatusLED(statusLedArr_breath[led_pulse_index]);
		}
		else{ //LED off
			SetStatusLED(0);
		}
		led_pulse_previousMillis = HAL_GetTick();
		led_pulse_index++;
	}
}

void get_lastPowerSetting(){
	Flash_Read_Data(FLASH_USER_LAST_POWER_ADDR, Flash_Tx_Data, 1);
	arrayIndex = Flash_Tx_Data[0];
	if(arrayIndex >= LedPowerArrayLenght){
		// Saved index is not valid for the currently configured power modes
		// (e.g. the power mode setting was changed to a shorter list)
		arrayIndex = 0;
	}
	if(remember_power_plus_one){
		arrayIndex = (arrayIndex + 1) % LedPowerArrayLenght;
		if (Flash_Tx_Data[0] != arrayIndex){
			Flash_Tx_Data[0] = arrayIndex;
			lastPower_save(arrayIndex);
		}
	}
}

void GetSensorData(void){
	get_PCBTemp();
	get_BusAndBatteryVoltage();
	get_ButtonStatus();
}

/* Accumulate run time and health records. Saves are rate limited to
 * protect flash endurance: record/event changes at most every 2 min,
 * run time every 30 minutes of accumulated on-time. */
void health_task(void){
	static uint32_t previousMillis = 0;
	uint32_t now = HAL_GetTick();
	if (previousMillis == 0){ // first call: just start the clock
		previousMillis = now;
		return;
	}
	uint32_t delta = now - previousMillis;
	previousMillis = now;

	if (activeState == ST_RUN){
		health_run_ms += delta;
		while (health_run_ms >= 60000){
			health_run_ms -= 60000;
			health.on_minutes++;
		}

		// Lowest bus voltage under load. Ignore implausible readings.
		uint32_t voltage_mV = (uint32_t)(sensor_values.busVoltage*1000.0f);
		if (voltage_mV > 1000 && voltage_mV + 100 < health.min_voltage_mV){
			health.min_voltage_mV = voltage_mV;
			health_dirty = 1;
		}
	}

	// Highest PCB temperature seen (at least +0.5 degC to limit writes)
	int32_t temperature_dC = (int32_t)(sensor_values.pcbTemperature*10.0f);
	if (temperature_dC > health.max_temperature_dC + 5){
		health.max_temperature_dC = temperature_dC;
		health_dirty = 1;
	}

	if (health_dirty && (now - health_lastSaveMillis) >= 120000){
		health_save();
	}
	else if (health.on_minutes >= health_saved_minutes + 30){
		health_save();
	}
}

/* Blocking UART prints. At 115200 baud a full line takes a few ms, which the
 * main loop tolerates. Interrupt-based transmit silently dropped messages
 * (HAL_BUSY) and reused its buffer while a previous transfer was in flight. */
#define UART_TX_TIMEOUT_MS 100

void debugPrint(UART_HandleTypeDef *huart, char _out[]){
	HAL_UART_Transmit(huart, (uint8_t *) _out, strlen(_out), UART_TX_TIMEOUT_MS);
}

void debugPrintln(UART_HandleTypeDef *huart, char _out[]) {
	debugPrint(huart, _out);
	debugPrint(huart, "\r\n");
}

/* Print a number with one decimal. printf with %f would add 10 kB to every update. */
void debugPrintTenths(UART_HandleTypeDef *huart, char label[], float value){
	char text[24];
	long tenths = (long)(value*10.0f + (value < 0 ? -0.5f : 0.5f));
	snprintf(text, sizeof(text), "%s%s%ld.%ld", label, tenths < 0 ? "-" : "", labs(tenths)/10, labs(tenths)%10);
	debugPrint(huart, text);
}

void debugPrintDUO(UART_HandleTypeDef *huart, char _out1[], char _out2[]) {
	debugPrint(huart, _out1);
	debugPrint(huart, _out2);
}

void debugPrintTRIO(UART_HandleTypeDef *huart, char _out1[], char _out2[], char _out3[]) {
	debugPrint(huart, _out1);
	debugPrint(huart, _out2);
	debugPrint(huart, _out3);
}

/* Response-driven driver for the Microchip RN4870/71 configuration.
 *
 * The module answers every command (AOK/ERR, a CMD> prompt on entering
 * command mode, a %REBOOT% status string when a reboot finished), and the
 * user guide forbids sending a command before the previous response has
 * arrived. Setup therefore polls the UART for the expected token instead
 * of sleeping fixed delays and hoping; the byte-wise RX interrupt is
 * suspended while a setup sequence owns the UART. */

// Hard-reset the Microchip RN4870/71 BLE (MODE high = application mode)
void BLE_reset(){
	HAL_GPIO_WritePin(GPIOA, BLE_MODE_Pin, GPIO_PIN_SET);
	HAL_GPIO_WritePin(GPIOA, BLE_RST_Pin, GPIO_PIN_RESET);
	HAL_Delay(200);
	HAL_GPIO_WritePin(GPIOA, BLE_RST_Pin, GPIO_PIN_SET);
}

/* Read the BLE UART until `token` is seen or `timeout_ms` passed. Received
 * bytes are echoed on the debug UART. Returns 1 on match, 0 on timeout or when
 * the button is pressed: the light is more important than the setup. */
int BLE_wait_for(const char *token, uint32_t timeout_ms){
	uint32_t start = HAL_GetTick();
	size_t match = 0;
	size_t len = strlen(token);
	uint8_t c;

	while ((HAL_GetTick() - start) < timeout_ms){
		WATCHDOG_KICK();
		get_HallButtonState();
		if (sensor_values.buttonState){
			ble_setup_aborted = 1;
			return 0;
		}
		if (HAL_UART_Receive(&huart1, &c, 1, 10) != HAL_OK){
			continue;
		}
		HAL_UART_Transmit(&huart2, &c, 1, UART_TX_TIMEOUT_MS); // echo module output
		if ((char)c == token[match]){
			match++;
			if (match == len){
				return 1;
			}
		}
		else{
			/* Restart the match. Only correct for tokens without repeated
			   prefixes (holds for CMD>, AOK, %REBOOT%): a token like "AAB"
			   would need a full prefix-function fallback. */
			match = ((char)c == token[0]) ? 1 : 0;
		}
	}
	debugPrintTRIO(&huart2, "BLE: timeout waiting for ", (char *)token, "\r\n");
	return 0;
}

/* Wait, but give up at once when the button is pressed. Returns 0 then. */
int BLE_delay(uint32_t ms){
	uint32_t start = HAL_GetTick();
	while ((HAL_GetTick() - start) < ms){
		WATCHDOG_KICK();
		get_HallButtonState();
		if (sensor_values.buttonState){
			ble_setup_aborted = 1;
			return 0;
		}
		__WFI();
	}
	return 1;
}

/* blink_statusLED() that stops when the button is pressed */
int BLE_blink(uint32_t blink_number, uint32_t blinkspeed){
	int ok = 1;
	for (uint32_t i = 0; i < blink_number && ok; i++){
		SetStatusLED(1000);
		ok = BLE_delay(20);
		SetStatusLED(0);
		ok = ok && BLE_delay(blinkspeed);
	}
	return ok;
}

/* Send one CR-terminated command and wait for the expected response. */
int BLE_command(const char *cmd, const char *expect, uint32_t timeout_ms){
	debugPrintTRIO(&huart2, "SEND: ", (char *)cmd, "\r\n");
	debugPrint(&huart1, (char *)cmd);
	debugPrint(&huart1, "\r"); // commands end with CR, no LF
	return BLE_wait_for(expect, timeout_ms);
}

/* Enter command mode. The $$$ escape sequence requires 100 ms of UART
 * silence before the first '$' and takes no CR; the module prompts CMD>
 * once command mode is active. */
int BLE_enter_command_mode(){
	if (!BLE_delay(200)){
		return 0;
	}
	debugPrintDUO(&huart2, "SEND: ", "$$$\r\n");
	debugPrint(&huart1, "$$$");
	return BLE_wait_for("CMD>", 1000);
}

/* Configure the RN4870/71, verifying every response. Returns 1 when the
 * whole sequence was acknowledged by the module, 0 on any timeout or when
 * the button was pressed (ble_setup_aborted).
 *
 * The module advertises with its factory MAC address; the app identifies
 * the lamp by the serialized device name (AxxBeam_XXXX), not by address. */
int setup_BLE_module(){
	int ok = 1;
	ble_setup_aborted = 0;

	/* Take the UART back from the byte-wise RX interrupt; setup owns it.
	   Re-armed before returning. */
	HAL_UART_AbortReceive(&huart1);
	__HAL_UART_CLEAR_FLAG(&huart1, UART_CLEAR_OREF);

	/* Hard-reset the module so setup starts from a known state. A missed
	   boot banner is not fatal: the CMD> prompt below is the real check. */
	BLE_reset();
	BLE_wait_for("%REBOOT%", 3000);
	ok = !ble_setup_aborted && BLE_blink(1,300); // one blink

	/* Factory reset first so nothing from an earlier (possibly
	   interrupted) setup survives. SF,1 reboots the module immediately. */
	ok = ok && BLE_enter_command_mode();
	ok = ok && BLE_command("SF,1", "%REBOOT%", 5000);

	/* Back on factory defaults: UART is 115200 8N1 (module default,
	   matches MX_USART1_UART_Init) and no services are enabled yet. */
	ok = ok && BLE_enter_command_mode();
	ok = ok && BLE_command("S-,AxxBeam", "AOK", 1000);// Device name AxxBeam_XXXX
	ok = ok && BLE_command("SS,C0", "AOK", 1000);// Device Info + UART Transparent services
	ok = ok && BLE_command("R,1", "%REBOOT%", 5000);// Reboot to apply settings

	if (!ble_setup_aborted){
		/* 5 blinks: BLE module configured. 3 slow blinks: setup failed, retried
		   next boot. The button only cuts the blinks short, the setup is over. */
		if (ok){
			BLE_blink(5,100);
		}
		else{
			BLE_blink(3,600);
		}
		ble_setup_aborted = 0;
	}

	/* Discard anything still in the receiver before handing the UART back
	   to the byte-wise interrupt: a byte arriving during the blink above
	   would otherwise raise ORE on the first received byte. */
	__HAL_UART_SEND_REQ(&huart1, UART_RXDATA_FLUSH_REQUEST);
	__HAL_UART_CLEAR_FLAG(&huart1, UART_CLEAR_OREF);
	HAL_UART_Receive_IT(&huart1, &byte, 1);
	return ok;
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  /* Relocate the vector table: the application runs from 0x08004000, above the
     bootloader. The bootloader sets this before jumping, but set it here too so
     the application is correct independently of how it was entered. */
  SCB->VTOR = APP_BASE_ADDR;
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_DAC3_Init();
  MX_OPAMP1_Init();
  MX_USART1_UART_Init();
  MX_CRC_Init();
  MX_TIM3_Init();
  MX_I2C2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
	/* The resident bootloader (flash pages 0-7) now owns early boot and OTA
	   entry; the application no longer jumps to any bootloader itself. */
	watchdog_start();

	HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
	HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adc1_buf, ADC1_BUF_LEN);//Start ADC DMA
	__HAL_DMA_DISABLE_IT(&hdma_adc1, DMA_IT_HT | DMA_IT_TC); // 1500 useless wake-ups per second
	HAL_TIM_Base_Start(&htim3);//Start Indicator LED Timer
	HAL_TIM_PWM_Start(&htim3,TIM_CHANNEL_2); //Start Indicator LED Pwm signal
	HAL_OPAMP_Start(&hopamp1);//Start OPAMP
	HAL_DAC_Start(&hdac3, DAC_CHANNEL_1);//Start DAC
	HAL_UART_Receive_IT(&huart1, &byte, 1);

	BLE_reset();

	sensors_init();

	// Load the health log and count this power-up. The increment is
	// persisted later by the rate-limited save in health_task: writing
	// flash on every plug-in would wear the page and open a torn-write
	// window at the exact moment the connector is most likely to bounce.
	health_load();
	health.boot_count++;
	health_dirty = 1;

  	// First boot after full chip erase, and BLE provisioning state
  	Flash_Read_Data(FLASH_USER_FIRST_START_ADDR, Flash_Rx_Data, BOOT_FLAG_WORDS);
  	uint8_t first_boot = (Flash_Rx_Data[0] != FIRST_BOOT_MAGIC);
  	ble_configured = (Flash_Rx_Data[1] == BLE_SETUP_DONE_MAGIC);

  	// Paired phones, and the random number their signatures are made for
  	pairing_load();
  	nonce_create();

	// If first boot
  	// (the flags page may also just be damaged: keep settings that are still valid)
  	if(first_boot && (!settings_load(Flash_Rx_Data))){

  		settings_store(settings_data_default);

  		uint32_t data_last_power[] = {0x00000000};
  		lastPower_save(data_last_power[0]);
  	}

  	if(first_boot){
  		ble_configured = 0;
  		boot_page_save();
  	}

  	/* Set up the Microchip RN4870/71 BLE module, in ST_IDLE. The done-flag is
  	   only persisted after a fully acknowledged setup, so a unit interrupted
  	   mid-provisioning (power pulled, watchdog) retries on the next boot
  	   instead of staying half-configured forever. */
  	ble_setup_pending = !ble_configured;

  	// Programming mode: the bootloader saw the button held at power-on and
  	// released again. With an older bootloader: it is held right now.
  	backup_access_enable();
  	uint32_t boot_request = (&TAMP->BKP0R)[BKP_BOOT_REQUEST_IDX];
  	(&TAMP->BKP0R)[BKP_BOOT_REQUEST_IDX] = 0;
  	if (boot_request == BOOT_REQUEST_MENU || boot_request == BOOT_REQUEST_NONE){
  		bootloader_generation = 2;
  	}
  	if(boot_request == BOOT_REQUEST_MENU || (boot_request != BOOT_REQUEST_NONE && sensor_values.buttonState)){
  		if (!settings_load(Flash_Rx_Data)){
  			settings_fallback(Flash_Rx_Data);
  		}
  		run_settings_menu();
  		line_valid = 0; // a command that came in meanwhile is outdated
  	}

  	// Read settings at start-up. Invalid CRC (erased, corrupt or pre-CRC
  	// flash content) or out-of-range values restore the defaults.
  	if (!settings_load(Flash_Rx_Data)){
  		settings_fallback(Flash_Rx_Data);
  	}
  	settings_store(Flash_Rx_Data); // repairs a damaged or missing copy, else writes nothing

  	apply_settings();

  	if (immediateStart){
  		activeState = ST_RUN;
  	}
  	else{
  		activeState = ST_IDLE;
  	}

  	// When started with the button, this happens at that moment. Doing it here
  	// too would add the "plus one step" twice.
  	if(immediateStart && remember_power){
  		get_lastPowerSetting();
	}


  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */

  while (1)
  {
	  WATCHDOG_KICK();
	  // Confirm a good boot after a few seconds of running so the bootloader's
	  // boot-attempt counter cannot trap a healthy image. A firmware that
	  // hardfaults during init never reaches this and is trapped into OTA mode.
	  static uint8_t boot_confirmed = 0;
	  if (!boot_confirmed && HAL_GetTick() > 3000){
		  clear_boot_attempts();
		  boot_confirmed = 1;
	  }
	  GetSensorData();
	  health_task();
	  if (ble_link_changed){
		  // The new key would go to whoever is connected now. (An update may
		  // continue after a reconnect: it gives nothing away.)
		  ble_link_changed = 0;
		  if (confirm_pending == CONFIRM_PAIR){
			  confirm_pending = CONFIRM_NONE;
			  debugPrintln(&huart1, "PAIRERR:CANCEL");
		  }
	  }
	  //Main Switch
	  switch (activeState) {
            case ST_IDLE: {
            	if (SOSmode){ // 4 s hold that started with the light on
            		confirm_pending = CONFIRM_NONE;
            		activeState = ST_RUN;
            		SetDAC(powerReduction(90)); // so that the first dot is lit from its start
            		break;
            	}

                // Turn off LED
    			SetDAC(0);
    			EnableLedArray(0);
    			requestedPower = 0;

    			shortPress =  0; // ignore shortpresses

    			if (ble_setup_pending && !confirm_pending && !longPress && !sensor_values.buttonState){
    				if (setup_BLE_module()){
    					ble_configured = 1;
    					boot_page_save();
    				}
    				// Interrupted by the button: again when the light is off. No
    				// answer from the module: again at the next start.
    				ble_setup_pending = ble_setup_aborted;
    			}

    			// Update or pairing requested over BLE: only the lamp's own button confirms it
    			if (confirm_pending){
    				if (physicalShortPress && confirm_pending == CONFIRM_PAIR){
    					confirm_pending = CONFIRM_NONE;
    					confirm_requests = 0;
    					pairing_complete();
    				}
    				else if (physicalShortPress){
    					debugPrintln(&huart1,"OTA confirmed, entering bootloader");
    					health_save(); // persist before the reset
    					request_ota_update(); // set the OTA flag and reset; the resident bootloader takes over
    				}
    				else if (longPress || HAL_GetTick() - confirm_sinceMillis >= BUTTON_CONFIRM_MS){
    					debugPrintln(&huart1, (confirm_pending == CONFIRM_PAIR) ? "PAIRERR:CANCEL" : "OTA request cancelled");
    					confirm_pending = CONFIRM_NONE;
    				}
    			}

    			//longPress brings Switch to next Case
    			if (longPress){
    				longPress=0;
	                activeState = ST_RUN;
	                EnableLedArray(1);

	                if(remember_power){
	                	get_lastPowerSetting();
	                }
	                else{
	                	arrayIndex = 0;
	                }

					ramp_LedPower(LedPowerArray[arrayIndex], 400);
    			}

    			if (confirm_pending == CONFIRM_OTA){
    				SetStatusLED(((HAL_GetTick()/100) & 1) ? 1000 : 0); // rapid blink: press to confirm
    			}
    			else if (confirm_pending == CONFIRM_PAIR){
    				uint32_t phase = (HAL_GetTick()/100) % 8; // double flashes: press to pair
    				SetStatusLED((phase == 0 || phase == 2) ? 1000 : 0);
    			}
    			else{
    				AnimateIdleLED();
    			}

    			break;
            }

            case ST_RUN: {
				// SOS morse code
				if(SOSmode){
					if(HAL_GetTick() - SOS_pulse_previousMillis >= SOS_pulse_Interval){
						EnableLedArray(SOS_morse[SOS_pulse_index]);
						SOS_pulse_index++;
						if(SOS_pulse_index >= sizeof(SOS_morse)){
							SOS_pulse_index=0;
						}
						SOS_pulse_previousMillis = HAL_GetTick();
					}
					else if(HAL_GPIO_ReadPin(ENABLE_GPIO_Port, ENABLE_Pin) == GPIO_PIN_SET
							&& HAL_GetTick() - SOS_pulse_previousMillis >= SOS_VOLTAGE_SETTLE_MS){
						// Judge the battery only under load. In the pauses it
						// rebounds, which would hide an empty battery from the
						// dimming and from the reserve mode debounce.
						requestedPower = 90;
						SetDAC(powerReduction(requestedPower));
					}

				}
        		else{
					//Set LED Power
					EnableLedArray(1);
					requestedPower = LedPowerArray[arrayIndex];
					SetDAC(powerReduction(requestedPower));
				}

    			// Cycle between output power levels in "LedPowerArray"
    			if (shortPress){
    				shortPress=0;
    				if (SOSmode){
    					// Leave SOS, back to the selected power level
    					SOSmode = 0;
    					break;
    				}
    				if (LedPowerArrayLenght > 1){
    					arrayIndex = (arrayIndex+1) % LedPowerArrayLenght;
    					ramp_LedPower(LedPowerArray[arrayIndex], 400);

    					if(remember_power){
    						Flash_Tx_Data[0] = arrayIndex;
    						lastPower_save(arrayIndex);
    					}
    				}
    			}

    			//Turn off LED if longPress
    			else if (longPress){
    				SOSmode = 0;
    				longPress=0;
    				//Dim down to 0
    				ramp_LedPower(0, 400);
					LedPower = 0;
    				activeState = ST_IDLE;
    				arrayIndex = 0;
    			}
                break;
            }
        }
		physicalShortPress = 0; // only meaningful in the pass that detected it

		if (line_valid==1){ // A new line has arrived
			// line_valid stays set while parsing: the RX interrupt will not
			// touch line_buffer until it is cleared at the end.
			debugPrintTRIO(&huart2,"RESPONCE: ", line_buffer, "\n"); // echo received line

			// A signed line holds one command, checked as a whole. A bad
			// signature must not fall through to the unsigned commands.
			const char *cmd = line_buffer;
			AuthResult auth = auth_check_line(line_buffer, &cmd);

			if (auth == AUTH_BAD){
				debugPrintln(&huart1, "AUTHERR:SIG");
			}

			else if (strstr(cmd, "__OTA__") != NULL){
				if (activeState == ST_RUN){
					// Never go dark on a rider because of a radio message
					debugPrintln(&huart1,"OTA refused: turn the light off first");
				}
				else if (confirm_pending == CONFIRM_PAIR){
					// The button press must mean what the user was told it means
					debugPrintln(&huart1,"OTA refused: pairing in progress");
				}
				else if (!confirm_start(CONFIRM_OTA)){
					debugPrintln(&huart1,"OTA refused: too many requests, unplug the lamp or wait 10 min");
				}
				else{
					debugPrintln(&huart1,"Received OTA Request, press the lamp button to confirm");
				}
			}

			else if (strstr(cmd, "__PAIR__:") != NULL){
				uint32_t id = auth_parse_id(strstr(cmd, "__PAIR__:") + 9);
				if (id == 0){
					debugPrintln(&huart1, "PAIRERR:ID");
				}
				else if (activeState == ST_RUN){
					debugPrintln(&huart1, "PAIRERR:LIGHT");
				}
				else if (confirm_pending == CONFIRM_OTA || (confirm_pending == CONFIRM_PAIR && id != pair_id)){
					debugPrintln(&huart1, "PAIRERR:BUSY");
				}
				else if (!confirm_start(CONFIRM_PAIR)){
					debugPrintln(&huart1, "PAIRERR:WAIT");
				}
				else{
					pair_id = id;
					debugPrintln(&huart1, "PAIR:PRESS");
				}
			}

			else if (strstr(cmd, "__AUTH__:") != NULL){
				char reply[AUTH_REPLY_MAX];
				if (!auth_has_nonce()){
					nonce_create();
				}
				auth_reply_status(reply, auth_parse_id(strstr(cmd, "__AUTH__:") + 9), bootloader_generation);
				debugPrintln(&huart1, reply);
			}

			else if (auth != AUTH_OK && (strstr(cmd, "__LONGPRESS__") != NULL || strstr(cmd, "__SHORTPRESS__") != NULL)){
				debugPrintln(&huart1, "AUTHERR:PAIR");
			}

			else if (strstr(cmd, "__LONGPRESS__") != NULL){
				debugPrintln(&huart1,"Received LONG Press Request");
				longPress = 1;
			}

			else if (strstr(cmd, "__SHORTPRESS__") != NULL){
				debugPrintln(&huart1,"Received SHORT Press Request");
				shortPress = 1;
			}

			else if (strstr(cmd, "__VERSION__") != NULL){
		  		snprintf(buffer, sizeof(buffer), "AxxBeam Version: %u.%u", major_version, minor_version);
		  		debugPrintln(&huart1, buffer);
			}

			else if (strstr(cmd, "__GETSET__") != NULL){
		  		snprintf(buffer, sizeof(buffer), "SETTINGS:%lu,%lu,%lu,%lu,%lu,%lu",
		  			Flash_Rx_Data[0], Flash_Rx_Data[1], Flash_Rx_Data[2],
		  			Flash_Rx_Data[3], Flash_Rx_Data[4], Flash_Rx_Data[5]);
		  		debugPrintln(&huart1, buffer);
			}

			else if (strstr(cmd, "__SET__:") != NULL){
				// Settings write from the app. Nothing is changed unless the
				// values parse, are in range, and survive a save + read-back
				// from flash; the reply always reflects what flash now holds.
				// strstr like the other commands: leading garbage (e.g. bytes
				// lost while a flash erase stalled the CPU) is tolerated.
				uint32_t new_settings[SETTINGS_WORDS];
				if (auth != AUTH_OK){
					debugPrintln(&huart1, "SETERR:PAIR");
				}
				else if (!settings_parse_list(strstr(cmd, "__SET__:") + 8, new_settings)){
					debugPrintln(&huart1, "SETERR:PARSE");
				}
				else if (!settings_values_valid(new_settings)){
					debugPrintln(&huart1, "SETERR:RANGE");
				}
				else{
					uint8_t saved = settings_store(new_settings);
					if (!settings_load(Flash_Rx_Data)){
						// Nothing valid in flash any more: restore a sane state
						settings_fallback(Flash_Rx_Data);
					}
					apply_settings();
					if (saved){
						snprintf(buffer, sizeof(buffer), "SETOK:%lu,%lu,%lu,%lu,%lu,%lu",
							Flash_Rx_Data[0], Flash_Rx_Data[1], Flash_Rx_Data[2],
							Flash_Rx_Data[3], Flash_Rx_Data[4], Flash_Rx_Data[5]);
						debugPrintln(&huart1, buffer);
					}
					else{
						debugPrintln(&huart1, "SETERR:SAVE");
					}
				}
			}

			else if (strstr(cmd, "__HEALTH__") != NULL){
				char health_buffer[96];
				snprintf(health_buffer, sizeof(health_buffer),
					"Boots:%lu On:%luh%02lum MaxT:%ld.%ldC MinV:%lu.%02luV ThermDim:%lu LowVolt:%lu",
					health.boot_count,
					health.on_minutes/60, health.on_minutes%60,
					health.max_temperature_dC/10, labs(health.max_temperature_dC%10),
					health.min_voltage_mV/1000, (health.min_voltage_mV%1000)/10,
					health.thermal_dim_events, health.low_voltage_events);
				debugPrintln(&huart1, health_buffer);
			}

			line_valid = 0; // done with line_buffer, release it to the RX interrupt
		}
		if(HAL_GetTick() - status_previousMillis >= status_Interval){
			debugPrintTenths(&huart1, "T:", sensor_values.pcbTemperature);
			debugPrintTenths(&huart1, " V:", sensor_values.batteryVoltage);
			debugPrintTenths(&huart1, " P:", LedPower);
			debugPrintTenths(&huart1, " C:", sensor_values.esitmatedBusCurrent);
			debugPrintln(&huart1, "");
			status_previousMillis = HAL_GetTick();
		}

		// Nothing left to do until the next interrupt; the SysTick comes every 1 ms
		__WFI();

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_MultiModeTypeDef multimode = {0};
  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV1;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.GainCompensation = 0;
  hadc1.Init.ScanConvMode = ADC_SCAN_ENABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.NbrOfConversion = 2;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc1.Init.OversamplingMode = DISABLE;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the ADC multi-mode
  */
  multimode.Mode = ADC_MODE_INDEPENDENT;
  if (HAL_ADCEx_MultiModeConfigChannel(&hadc1, &multimode) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_247CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_2;
  sConfig.Rank = ADC_REGULAR_RANK_2;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief CRC Initialization Function
  * @param None
  * @retval None
  */
static void MX_CRC_Init(void)
{

  /* USER CODE BEGIN CRC_Init 0 */

  /* USER CODE END CRC_Init 0 */

  /* USER CODE BEGIN CRC_Init 1 */

  /* USER CODE END CRC_Init 1 */
  hcrc.Instance = CRC;
  hcrc.Init.DefaultPolynomialUse = DEFAULT_POLYNOMIAL_ENABLE;
  hcrc.Init.DefaultInitValueUse = DEFAULT_INIT_VALUE_ENABLE;
  hcrc.Init.InputDataInversionMode = CRC_INPUTDATA_INVERSION_NONE;
  hcrc.Init.OutputDataInversionMode = CRC_OUTPUTDATA_INVERSION_DISABLE;
  hcrc.InputDataFormat = CRC_INPUTDATA_FORMAT_BYTES;
  if (HAL_CRC_Init(&hcrc) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN CRC_Init 2 */

  /* USER CODE END CRC_Init 2 */

}

/**
  * @brief DAC3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_DAC3_Init(void)
{

  /* USER CODE BEGIN DAC3_Init 0 */

  /* USER CODE END DAC3_Init 0 */

  DAC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN DAC3_Init 1 */

  /* USER CODE END DAC3_Init 1 */

  /** DAC Initialization
  */
  hdac3.Instance = DAC3;
  if (HAL_DAC_Init(&hdac3) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT1 config
  */
  sConfig.DAC_HighFrequency = DAC_HIGH_FREQUENCY_INTERFACE_MODE_AUTOMATIC;
  sConfig.DAC_DMADoubleDataMode = DISABLE;
  sConfig.DAC_SignedFormat = DISABLE;
  sConfig.DAC_SampleAndHold = DAC_SAMPLEANDHOLD_DISABLE;
  sConfig.DAC_Trigger = DAC_TRIGGER_NONE;
  sConfig.DAC_Trigger2 = DAC_TRIGGER_NONE;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_DISABLE;
  sConfig.DAC_ConnectOnChipPeripheral = DAC_CHIPCONNECT_INTERNAL;
  sConfig.DAC_UserTrimming = DAC_TRIMMING_FACTORY;
  if (HAL_DAC_ConfigChannel(&hdac3, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DAC3_Init 2 */

  /* USER CODE END DAC3_Init 2 */

}

/**
  * @brief I2C2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C2_Init(void)
{

  /* USER CODE BEGIN I2C2_Init 0 */

  /* USER CODE END I2C2_Init 0 */

  /* USER CODE BEGIN I2C2_Init 1 */

  /* USER CODE END I2C2_Init 1 */
  hi2c2.Instance = I2C2;
  hi2c2.Init.Timing = 0x00503D58;
  hi2c2.Init.OwnAddress1 = 0;
  hi2c2.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c2.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c2.Init.OwnAddress2 = 0;
  hi2c2.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c2.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c2.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c2) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c2, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c2, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C2_Init 2 */

  /* USER CODE END I2C2_Init 2 */

}

/**
  * @brief OPAMP1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_OPAMP1_Init(void)
{

  /* USER CODE BEGIN OPAMP1_Init 0 */

  /* USER CODE END OPAMP1_Init 0 */

  /* USER CODE BEGIN OPAMP1_Init 1 */

  /* USER CODE END OPAMP1_Init 1 */
  hopamp1.Instance = OPAMP1;
  hopamp1.Init.PowerMode = OPAMP_POWERMODE_NORMALSPEED;
  hopamp1.Init.Mode = OPAMP_FOLLOWER_MODE;
  hopamp1.Init.NonInvertingInput = OPAMP_NONINVERTINGINPUT_DAC;
  hopamp1.Init.InternalOutput = DISABLE;
  hopamp1.Init.TimerControlledMuxmode = OPAMP_TIMERCONTROLLEDMUXMODE_DISABLE;
  hopamp1.Init.UserTrimming = OPAMP_TRIMMING_FACTORY;
  if (HAL_OPAMP_Init(&hopamp1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN OPAMP1_Init 2 */

  /* USER CODE END OPAMP1_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 80-1;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 999;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */
  HAL_TIM_MspPostInit(&htim3);

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart1, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart1, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 256000;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart2, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart2, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMAMUX1_CLK_ENABLE();
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Channel1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, ENABLE_Pin|RED_LED_Pin|BLE_RST_Pin|BLE_MODE_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : ENABLE_Pin RED_LED_Pin BLE_RST_Pin BLE_MODE_Pin */
  GPIO_InitStruct.Pin = ENABLE_Pin|RED_LED_Pin|BLE_RST_Pin|BLE_MODE_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
