#ifndef INC_EEPROM_FLASH_H_
#define INC_EEPROM_FLASH_H_
/* Includes ------------------------------------------------------------------*/
#include "stdint.h"

/* Definitions ---------------------------------------------------------------*/
/* User data, the last four 2 KB pages. Updates never touch them. */
#define FLASH_USER_HEALTH_ADDR        0x0801E000U /* page 60: health log (hours, records, counters) */
#define FLASH_USER_FIRST_START_ADDR   0x0801E800U /* page 61: boot flags, paired phones */
#define FLASH_USER_SETTINGS_ADDR      0x0801F000U /* page 62: settings */
#define FLASH_USER_LAST_POWER_ADDR    0x0801F800U /* page 63: last power index, second copy of the settings */

/* Set while Flash_Read_Data reads the user data pages. A flash ECC error in that
 * window is reported through flash_user_ecc_error by the NMI handler. */
extern volatile uint8_t flash_user_read_active;
extern volatile uint8_t flash_user_ecc_error;

/* Function prototypes -------------------------------------------------------*/
uint32_t GetPage(uint32_t Addr);
void Flash_Read_Data(uint32_t StartPageAddress, uint32_t *RxBuf, uint16_t numberofwords);
uint32_t Flash_Write_Data (uint32_t StartPageAddress, uint32_t *Data, uint16_t numberofwords);

#endif /* INC_EEPROM_FLASH_H_ */
