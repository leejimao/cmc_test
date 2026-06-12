#include "./SYSTEM/sys/sys.h"
#include "./SYSTEM/usart/usart.h"
#include "./SYSTEM/delay/delay.h"
#include "./BSP/MPU/mpu.h"
#include "./BSP/SDRAM/sdram.h"
#include "./IAP/iap.h"
#include "./BSP/FMC/fmc.h"
#include <stdio.h>
#include <string.h>


#define SIZE_BOOTLOADER (128U * 1024U) /* 128 KB */
#define SIZE_CONFIG (64U * 1024U)      /* 64 KB */
#define SIZE_APP_ACTIVE (896U * 1024U) /* 896 KB */
#define SIZE_BACKUP_A (960U * 1024U)   /* 960 KB - 调整以对齐 Bank2 */
#define SIZE_BACKUP_B (896U * 1024U)   /* 896 KB - 位于 Bank2 */

/* 分区起始地址 */
#define ADDR_BOOTLOADER 0x08000000                        /* 0x08000000 */
#define ADDR_CONFIG   (ADDR_BOOTLOADER + SIZE_BOOTLOADER) /* 0x08020000 */
#define ADDR_CONFIG_RUN (ADDR_CONFIG + FLAG_PAGE_SIZE)    /* 0x08021000 */
#define ADDR_CONFIG_A (ADDR_CONFIG_RUN + FLAG_PAGE_SIZE)  /* 0x08022000 */
#define ADDR_CONFIG_B (ADDR_CONFIG_A + FLAG_PAGE_SIZE)    /* 0x08023000 */
#define ADDR_APP_ACTIVE (ADDR_CONFIG + SIZE_CONFIG)       /* 0x08030000 */
#define ADDR_BACKUP_A (ADDR_APP_ACTIVE + SIZE_APP_ACTIVE) /* 0x08110000 */
#define ADDR_BACKUP_B 0x08200000U                         /* 0x08200000 */


#define OTA_FILE_SIZE_MIN (0x800)
#define OTA_FILE_SIZE_MAX (0x80000)

int main(void)
{
	uint32_t aulRdBuff[256] = {0};
	uint32_t ullastLen = 0;
	uint32_t addr = 0;
	uint32_t ulfilesize = 0;

	uint8_t auKeyBuff[256] = {0};
	uint8_t auSha256Buff[32] = {0};
	
	fmc_state_enum fmc_state = FMC_READY;
	char yctech_buff[] = "yctech\r\n";
	char rltech_buff[] = "rltech\r\n";
	
	static float bTol = 1e-6;

	bTol += 1;
	if(bTol > 2)
	{
		bTol -= 1;
	}
	sys_cache_enable();                     /* ʹ��CPU cache */
	delay_init(600);                        /* ��ʱ��ʼ�� */
	usart_init(1000000);                     /* ��ʼ��USART */  
	mpu_memory_protection();                /* ������ش洢���� */  
	sdram_init(EXMC_SDRAM_DEVICE0);         /* ��ʼ��SDRAM */

	__disable_irq();
	fmc_unlock();
	for(uint8_t i = 0; i < 8; i++){
		auKeyBuff[i] = *(uint8_t *)(ADDR_CONFIG + i);
	}
	
	printf("bootloader %s ", (char *)aulRdBuff);
	if(0 == memcmp((char *)auKeyBuff, yctech_buff, strlen(yctech_buff))){
		// have update flag, then update new firmware
		
		//first copy app_active firmware to backup_b area
		
		// read app_run configure info
		ulfilesize = *(uint32_t *)(ADDR_CONFIG_RUN);
		if((ulfilesize > OTA_FILE_SIZE_MIN) && (ulfilesize < OTA_FILE_SIZE_MAX)){
		
			for(addr = 0; (addr + 1024) < ulfilesize; addr += 1024){
				for(uint32_t i = 0, j = 0; i < 1024; i += 4, j++){
					aulRdBuff[j] = *(uint32_t *)(ADDR_APP_ACTIVE + addr + i);
				}
				fmc_write_data(ADDR_BACKUP_B + addr, aulRdBuff, (1024 >> 2));			
			}
			
			ullastLen = ulfilesize - addr;
			for(uint32_t i = 0, j = 0; i < ullastLen; i += 4, j++){
				aulRdBuff[j] = *(uint32_t *)(ADDR_APP_ACTIVE + addr + i);
			}
			fmc_write_data(ADDR_BACKUP_B + addr, aulRdBuff, (ullastLen >> 2));
			
			// erase backup_b area config
			fmc_unlock();
			fmc_flag_clear(FMC_FLAG_WPERR);
			fmc_flag_clear(FMC_FLAG_PGSERR);		
			fmc_flag_clear(FMC_FLAG_RPERR);
			fmc_flag_clear(FMC_FLAG_RSERR);
			fmc_flag_clear(FMC_FLAG_ECCCOR);
			fmc_flag_clear(FMC_FLAG_ECCDET);
			fmc_flag_clear(FMC_FLAG_OBMERR);
			for(uint8_t i = 0; i < 3; i++){
				if (*(volatile uint32_t *)ADDR_CONFIG_B != 0XFFFFFFFF)     /* 有非0XFFFFFFFF的地方,要擦除这个扇区 */
				{
					fmc_erase_data(ADDR_CONFIG_B, FLAG_PAGE_SIZE);
					//fmc_state = fmc_sector_erase(ADDR_CONFIG);           /* 擦除扇区 */

					if (FMC_READY == fmc_state)             
					{
						//fmc_all_flags_clear();                         /* 清除FMC标志位 */
						//SCB_CleanInvalidateDCache();                   /* 清除无效的D-Cache */				
						//break;                                     /* 发生错误 */
					}
				 }
				else
				{
					break;
				}
			}

			// read 128 byte of app_run addr configure to write backup_b configure 
			for(uint32_t i = 0, j = 0; i < 128; i += 4, j++){
				aulRdBuff[j] = *(uint32_t *)(ADDR_CONFIG_RUN + i);
			}
			fmc_write_data(ADDR_CONFIG_B, aulRdBuff, (128 >> 2));
		}		
		
		//second copy backup_a firmware to app_active area
		ulfilesize = *(uint32_t *)(ADDR_CONFIG_A);
		if((ulfilesize < OTA_FILE_SIZE_MIN) || (ulfilesize > OTA_FILE_SIZE_MAX)){
			goto next_step;
		}

		for(uint8_t i = 0; i < 32; i++){
			auSha256Buff[i] = *(uint8_t *)(0x10 + ADDR_CONFIG_A + i);
		}
		printf("***have new program upgrade  ulfilesize= %x\r\n", ulfilesize);

		// copy backup_a version to app_active
		for(addr = 0; (addr + 1024) < ulfilesize; addr += 1024){
			for(uint32_t i = 0, j = 0; i < 1024; i += 4, j++){
				aulRdBuff[j] = *(uint32_t *)(ADDR_BACKUP_A + addr + i);
			}
			fmc_write_data(ADDR_APP_ACTIVE + addr, aulRdBuff, (1024 >> 2));			
		}
		
		ullastLen = ulfilesize - addr;
		for(uint32_t i = 0, j = 0; i < ullastLen; i += 4, j++){
			aulRdBuff[j] = *(uint32_t *)(ADDR_BACKUP_A + addr + i);
		}
		fmc_write_data(ADDR_APP_ACTIVE + addr, aulRdBuff, (ullastLen >> 2));

		#if 1
		// erase upgrade flag
		fmc_unlock();
		fmc_flag_clear(FMC_FLAG_WPERR);
		fmc_flag_clear(FMC_FLAG_PGSERR);		
		fmc_flag_clear(FMC_FLAG_RPERR);
		fmc_flag_clear(FMC_FLAG_RSERR);
		fmc_flag_clear(FMC_FLAG_ECCCOR);
		fmc_flag_clear(FMC_FLAG_ECCDET);
		fmc_flag_clear(FMC_FLAG_OBMERR);
		for(uint8_t i = 0; i < 3; i++){
			if (*(volatile uint32_t *)ADDR_CONFIG != 0XFFFFFFFF)     /* 有非0XFFFFFFFF的地方,要擦除这个扇区 */
			{
				fmc_erase_data(ADDR_CONFIG, FLAG_PAGE_SIZE);
				if (FMC_READY == fmc_state)             
				{
					//fmc_all_flags_clear();                         /* 清除FMC标志位 */
					//SCB_CleanInvalidateDCache();                   /* 清除无效的D-Cache */				
					//break;                                     /* 发生错误 */
				}
			 }
			else
			{
				
				break;
			}
		}
		
		// update config_a configrue info
		fmc_unlock();
		fmc_flag_clear(FMC_FLAG_WPERR);
		fmc_flag_clear(FMC_FLAG_PGSERR);		
		fmc_flag_clear(FMC_FLAG_RPERR);
		fmc_flag_clear(FMC_FLAG_RSERR);
		fmc_flag_clear(FMC_FLAG_ECCCOR);
		fmc_flag_clear(FMC_FLAG_ECCDET);
		fmc_flag_clear(FMC_FLAG_OBMERR);
		
		
		for(uint8_t i = 0; i < 3; i++){
			if (*(volatile uint32_t *)ADDR_CONFIG_RUN != 0XFFFFFFFF)     /* 有非0XFFFFFFFF的地方,要擦除这个扇区 */
			{
				fmc_erase_data(ADDR_CONFIG_RUN, FLAG_PAGE_SIZE);

				if (FMC_READY == fmc_state)             
				{
					//fmc_all_flags_clear();                         /* 清除FMC标志位 */
					//SCB_CleanInvalidateDCache();                   /* 清除无效的D-Cache */				
					//break;                                     /* 发生错误 */
				}
			 }
			else
			{
				break;
			}
		}
		// read 128 byte of app_run addr configure to write backup_b configure 
		for(uint32_t i = 0, j = 0; i < 128; i += 4, j++){
			aulRdBuff[j] = *(uint32_t *)(ADDR_CONFIG_A + i);
		}
		fmc_unlock();
		fmc_flag_clear(FMC_FLAG_WPERR);
		fmc_flag_clear(FMC_FLAG_PGSERR);		
		fmc_flag_clear(FMC_FLAG_RPERR);
		fmc_flag_clear(FMC_FLAG_RSERR);
		fmc_flag_clear(FMC_FLAG_ECCCOR);
		fmc_flag_clear(FMC_FLAG_ECCDET);
		fmc_flag_clear(FMC_FLAG_OBMERR);
		fmc_write_data(ADDR_CONFIG_RUN, aulRdBuff, (128 >> 2));	
		
		printf("ADDR_CONFIG_RUN = 0x%08x ", ADDR_CONFIG_RUN);
		
		for(uint32_t i = 0, j = 0; i < 128; i += 4, j++){
			aulRdBuff[j] = *(uint32_t *)(ADDR_CONFIG_RUN + i);
			printf("0x%08x ", aulRdBuff[j]);
		}
#endif		
		
	}
	else if(0 == memcmp(auKeyBuff, rltech_buff, strlen(rltech_buff))){ // rollback firmware to last version

		ulfilesize = *(uint32_t *)(ADDR_CONFIG_B);
		if((ulfilesize < OTA_FILE_SIZE_MIN) || (ulfilesize > OTA_FILE_SIZE_MAX)){
			goto next_step;
		}
		
		//first copy backup_b firmware to app_run area
		for(addr = 0; (addr + 1024) < ulfilesize; addr += 1024){
			for(uint32_t i = 0, j = 0; i < 1024; i += 4, j++){
				aulRdBuff[j] = *(uint32_t *)(ADDR_BACKUP_B + addr + i);
			}
			fmc_write_data(ADDR_APP_ACTIVE + addr, aulRdBuff, (1024 >> 2));			
		}
		
		ullastLen = ulfilesize - addr;
		for(uint32_t i = 0, j = 0; i < ullastLen; i += 4, j++){
			aulRdBuff[j] = *(uint32_t *)(ADDR_BACKUP_B + addr + i);
		}
		fmc_write_data(ADDR_APP_ACTIVE + addr, aulRdBuff, (ullastLen >> 2));


		// update config_run configrue info
		fmc_unlock();
		fmc_flag_clear(FMC_FLAG_WPERR);
		fmc_flag_clear(FMC_FLAG_PGSERR);		
		fmc_flag_clear(FMC_FLAG_RPERR);
		fmc_flag_clear(FMC_FLAG_RSERR);
		fmc_flag_clear(FMC_FLAG_ECCCOR);
		fmc_flag_clear(FMC_FLAG_ECCDET);
		fmc_flag_clear(FMC_FLAG_OBMERR);
		for(uint8_t i = 0; i < 3; i++){
			if (*(volatile uint32_t *)ADDR_CONFIG_RUN != 0XFFFFFFFF)     /* 有非0XFFFFFFFF的地方,要擦除这个扇区 */
			{
				fmc_erase_data(ADDR_CONFIG_RUN, FLAG_PAGE_SIZE);
				//fmc_state = fmc_sector_erase(ADDR_CONFIG);           /* 擦除扇区 */

				if (FMC_READY == fmc_state)             
				{
					//fmc_all_flags_clear();                         /* 清除FMC标志位 */
					//SCB_CleanInvalidateDCache();                   /* 清除无效的D-Cache */				
					//break;                                     /* 发生错误 */
				}
			 }
			else
			{
				break;
			}
		}
		// read 128 byte of app_run addr configure to write backup_b configure 
		for(uint32_t i = 0, j = 0; i < 128; i += 4, j++){
			aulRdBuff[j] = *(uint32_t *)(ADDR_CONFIG_B + i);
		}
		
		fmc_write_data(ADDR_CONFIG_RUN, aulRdBuff, (128 >> 2));
		
		for(uint8_t i = 0; i < 3; i++){
			if (*(volatile uint32_t *)ADDR_CONFIG != 0XFFFFFFFF)     /* 有非0XFFFFFFFF的地方,要擦除这个扇区 */
			{
				fmc_erase_data(ADDR_CONFIG, FLAG_PAGE_SIZE);
				//fmc_state = fmc_sector_erase(ADDR_CONFIG);           /* 擦除扇区 */

				if (FMC_READY == fmc_state)             
				{
					//fmc_all_flags_clear();                         /* 清除FMC标志位 */
					//SCB_CleanInvalidateDCache();                   /* 清除无效的D-Cache */				
					//break;                                     /* 发生错误 */
				}
			 }
			else
			{
				break;
			}
		}		
	}
	else{
	
	}
	
	
	

next_step:
	SCB_CleanDCache();
	SCB_InvalidateICache();
	fmc_lock();

#if 1
	printf("\r\nADDR_CONFIG_RUN  ");
	for(uint32_t i = 0; i < 48; i++){
		auKeyBuff[i] = *(uint8_t *)(ADDR_CONFIG_RUN + i);
		printf(" %02x", auKeyBuff[i]);
	}
	
	printf("\r\nADDR_CONFIG_A    ");
	for(uint32_t i = 0 ; i < 48; i++){
		auKeyBuff[i] = *(uint8_t *)(ADDR_CONFIG_A + i);
		printf(" %02x", auKeyBuff[i]);
	}

	printf("\r\nADDR_CONFIG_B    ");
	for(uint32_t i = 0; i < 48; i++){
		auKeyBuff[i] = *(uint8_t *)(ADDR_CONFIG_B + i);
		printf(" %02x", auKeyBuff[i]);
	}
	
	ulfilesize = *(volatile  uint32_t *)(ADDR_APP_ACTIVE);
    printf("\r\n***BOOT_GOTO_APP = %08x**\r\n", ulfilesize);

	
	
	iap_load_app(ADDR_APP_ACTIVE); /* ִ��FLASH APP���� */
	while(1);
#else
	printf("***APP_TEST**");
#endif
}




