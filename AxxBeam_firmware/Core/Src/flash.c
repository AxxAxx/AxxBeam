#include <flash.h>
#include "main.h"
#include <math.h>
#include <stdio.h>
#include "stdlib.h"

uint32_t GetPage(uint32_t Addr)
{
  return (Addr - FLASH_BASE) / FLASH_PAGE_SIZE;;
}

volatile uint8_t flash_user_read_active = 0;
volatile uint8_t flash_user_ecc_error = 0;

/* Read user data. A record torn by power loss can hold an uncorrectable ECC
 * error, which raises an NMI on read; NMI_Handler flags it and returns here. The
 * whole record is then reported as erased (0xFFFFFFFF), so the caller falls back
 * to its defaults for this record only and the other pages are left alone. */
void Flash_Read_Data(uint32_t StartPageAddress, uint32_t *RxBuf, uint16_t numberofwords)
{
	flash_user_ecc_error = 0;
	flash_user_read_active = 1;
	__DSB();

	for (uint16_t i = 0; i < numberofwords; i++)
	{
		RxBuf[i] = *(__IO uint32_t *)StartPageAddress;
		StartPageAddress += 8; // one 32-bit word is stored per 64-bit flash double word
	}

	__DSB();
	__ISB(); // let a pending ECC NMI be taken before the window closes
	flash_user_read_active = 0;

	if (flash_user_ecc_error)
	{
		for (uint16_t i = 0; i < numberofwords; i++)
		{
			RxBuf[i] = 0xFFFFFFFFU;
		}
	}
}

uint32_t Flash_Write_Data (uint32_t StartPageAddress, uint32_t *Data, uint16_t numberofwords)
{
	static FLASH_EraseInitTypeDef EraseInitStruct;

		uint32_t PageError;
	int sofar=0;

	  /* Unlock the Flash to enable the flash control register access *************/
	   HAL_FLASH_Unlock();

	   /* Erase the user Flash area*/

	   uint32_t StartPage = GetPage(StartPageAddress);
	  uint32_t EndPageAdress = StartPageAddress + numberofwords*8 - 1; // one 32-bit word per 64-bit double word
	  uint32_t EndPage = GetPage(EndPageAdress);

		 /* Clear errors left by an earlier operation (OPTVERR: set on virgin
		  * samples), they would make this one fail */
		  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_SR_ERRORS);

	   /* Fill EraseInit structure*/
		EraseInitStruct.TypeErase   = FLASH_TYPEERASE_PAGES;
		EraseInitStruct.Page        = StartPage;
		EraseInitStruct.NbPages     = (EndPage - StartPage) + 1;

	   if (HAL_FLASHEx_Erase(&EraseInitStruct, &PageError) != HAL_OK)
	   {
	     /*Error occurred while page erase.*/
		  HAL_FLASH_Lock();
		  return HAL_FLASH_GetError();
	   }

	   /* Program the user Flash area word by word*/

	   while (sofar<numberofwords)
	   {
	     if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, StartPageAddress, Data[sofar]) == HAL_OK)
	     {
	    	 StartPageAddress += 8;//8  // use StartPageAddress += 2 for half word and 8 for double word
	    	 sofar++;
	     }
	     else
	     {
	       /* Error occurred while writing data in Flash memory*/
	    	 HAL_FLASH_Lock();
	    	 return HAL_FLASH_GetError ();
	     }
	   }

	   /* Lock the Flash to disable the flash control register access (recommended
	      to protect the FLASH memory against possible unwanted operation) *********/
	   HAL_FLASH_Lock();

	   return 0;
}
