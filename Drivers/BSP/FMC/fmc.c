/**
 ****************************************************************************************************
 * @file        fmc.c
 * @version     V1.0
 * @brief       GD32内部FLASH读写 驱动代码
 ****************************************************************************************************
 * @attention   Waiken-Smart 慧勤智远
 *
 * 实验平台:    GD32H757ZMT6小系统板
 *
 ****************************************************************************************************
 */
 
#include "./BSP/FMC/fmc.h"
#include "./SYSTEM/delay/delay.h"
#include "./SYSTEM/usart/usart.h"


/**
 * @brief       清除所有FMC标志 
 * @param       无
 * @retval      无
 */
void fmc_all_flags_clear(void)
{
    fmc_flag_clear(FMC_FLAG_END);
    fmc_flag_clear(FMC_FLAG_WPERR);
    fmc_flag_clear(FMC_FLAG_PGSERR);
    fmc_flag_clear(FMC_FLAG_RPERR);
    fmc_flag_clear(FMC_FLAG_RSERR);
    fmc_flag_clear(FMC_FLAG_ECCCOR);
    fmc_flag_clear(FMC_FLAG_ECCDET);
    fmc_flag_clear(FMC_FLAG_OBMERR);
}



void fmc_erase_data(uint32_t addr, uint16_t data_lengh)
{
	uint32_t erase_addr = 0;
	uint32_t erase_addr_size = 0;

	erase_addr_size = (data_lengh >> 12);
	if( data_lengh % FLAG_PAGE_SIZE !=0)
	{
		erase_addr_size++;
	}
	erase_addr_size <<= 12;
	fmc_unlock();

	fmc_flag_clear(FMC_FLAG_WPERR);
	fmc_flag_clear(FMC_FLAG_PGSERR);		
	fmc_flag_clear(FMC_FLAG_RPERR);
	fmc_flag_clear(FMC_FLAG_RSERR);
	fmc_flag_clear(FMC_FLAG_ECCCOR);
	fmc_flag_clear(FMC_FLAG_ECCDET);
	fmc_flag_clear(FMC_FLAG_OBMERR);
	for(; erase_addr < erase_addr_size; )
	{
		fmc_sector_erase(addr + erase_addr);

		fmc_flag_clear(FMC_FLAG_WPERR);
		fmc_flag_clear(FMC_FLAG_PGSERR);		
		fmc_flag_clear(FMC_FLAG_RPERR);
		fmc_flag_clear(FMC_FLAG_RSERR);
		fmc_flag_clear(FMC_FLAG_ECCCOR);
		fmc_flag_clear(FMC_FLAG_ECCDET);
		fmc_flag_clear(FMC_FLAG_OBMERR);
		erase_addr+=FLAG_PAGE_SIZE;
	}
}


/**
 * @brief       从FLASH指定地址开始,写入指定长度的数据(自动擦除)
 * @note        本函数写地址如果非0XFF,那么会先擦除整个扇区且不保存扇区数据.
 *              所以写非0XFF的地址,将导致整个扇区数据丢失.
 *              建议写之前确保扇区里没有重要数据,最好是整个扇区先擦除了,然后慢慢往后写.
 * @param       address    : 起始地址(此地址必须为4的倍数!!,否则写入出错!)
 * @param       pbuf       : 数据指针
 * @param       length     : 要写入的字(32位)数
 * @retval      无
 */
void fmc_write_data(uint32_t address, uint32_t *pbuf, uint32_t length)
{
    fmc_state_enum fmc_state = FMC_READY;
    uint32_t addrx = 0;
    uint32_t endaddr = 0;
    uint32_t data;
    
    if (address < FMC_START_ADDRESS || address % 4 ||   /* 写入地址小于 FMC_START_ADDRESS, 或不是4的整数倍, 非法. */
        address > (FMC_END_ADDRESS))                    /* 写入地址大于 FMC_END_ADDRESS, 非法. */
    {
        return;
    }
    
    fmc_unlock();                     /* 解锁FMC_CTL寄存器 */
    
    fmc_all_flags_clear();            /* 清除FMC标志位  */
  
    addrx = address;                  /* 写入的起始地址 */
    endaddr = address + length * 4;   /* 写入的结束地址 */

    while (addrx < endaddr)           /* 扫清一切障碍.(对非FFFFFFFF的地方,先擦除) */
    {
        if (*(volatile uint32_t *)addrx != 0XFFFFFFFF)     /* 有非0XFFFFFFFF的地方,要擦除这个扇区 */
        {          
            fmc_state = fmc_sector_erase(addrx);           /* 擦除扇区 */
          
            if (FMC_READY != fmc_state)             
            {
                break;                                     /* 发生错误 */
            }
            
            fmc_all_flags_clear();                         /* 清除FMC标志位 */
            SCB_CleanInvalidateDCache();                   /* 清除无效的D-Cache */
        }
        else
        {
            addrx += 4;
        }
    }
    
    if (FMC_READY == fmc_state)
    {
        while (address < endaddr)          /* 写入地址小于结束地址，还未写完 */
        {
            data = *(uint32_t *)pbuf;      /* 一次写入32位数据(一个字) */

            if (FMC_READY != fmc_word_program(address, data)) /* 写入数据 */
            {
                 break;                    /* 写入出错 */  
            }
            
            address += 4;                  /* 写地址偏移4个字节 */
            pbuf++;                        /* 偏移到下一个数据首地址 */
            fmc_all_flags_clear();         /* 清除FMC标志位 */         
        }
    }

    SCB_CleanInvalidateDCache();           /* 清除无效的D-Cache */
    
    fmc_lock();                            /* 锁定FMC_CTL寄存器 */
}

/**
 * @brief       从指定地址开始,读出指定长度的数据
 * @param       address    : 起始地址
 * @param       pbuf       : 数据指针
 * @param       length     : 要读取的字(32位)数
 * @retval      无
 */
void fmc_read_data(uint32_t address, uint32_t *pbuf, uint32_t length)
{ 
    uint32_t i;
  
    for (i = 0; i < length; i++)
    {
        pbuf[i] = *(volatile uint32_t *)address;     /* 读取4个字节(1个字) */
        address += 4;                                /* 偏移4个字节 */
    }
}

/******************************************************************************************/
/* 测试用代码 */

/**
 * @brief       测试写数据(写1个字)
 * @param       waddr : 起始地址
 * @param       wdata : 要写入的数据
 * @retval      无
 */
void fmc_test_write(uint32_t waddr, uint32_t wdata)
{
    fmc_write_data(waddr, &wdata, 1);     /* 写入一个字 */
}

/**
 * @brief       测试读数据(读1个字)
 * @param       raddr : 读取地址
 * @retval      读取到的数据 (32位)
 */
uint32_t fmc_test_read(uint32_t raddr)
{
    return *(volatile uint32_t *)raddr;   /* 读取一个字 */
}

/**
 * @brief       获取共享RAM中的TCM大小
 * @param       无
 * @retval      无
 */
void test_get_tcm_size(void)
{
    uint32_t itcm_kb_size, dtcm_kb_size; 

    /* 获取共享RAM中ITCM和DTCM大小 */
    itcm_kb_size = ob_itcm_shared_ram_size_get();
    dtcm_kb_size = ob_dtcm_shared_ram_size_get();
    
    printf("\r\nitcm_size=%dKB, dtcm_size=%dKB\r\n", itcm_kb_size, dtcm_kb_size);
}








