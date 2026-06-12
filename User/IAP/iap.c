#include "./IAP/iap.h"
#include "./SYSTEM/usart/usart.h"
#include "./SYSTEM/delay/delay.h"
#include "./BSP/FMC/fmc.h"


iapfun jump2app;
uint32_t g_iapbuf[512];       /* 2K字节缓存 */

/**
 * @brief       IAP写入APP BIN
 * @param       appxaddr : 应用程序的起始地址
 * @param       appbuf   : 应用程序CODE
 * @param       appsize  : 应用程序大小(字节)
 * @retval      无
 */
void iap_write_appbin(uint32_t appxaddr, uint8_t *appbuf, uint32_t appsize)
{
    uint32_t t;
    uint16_t i = 0;
    uint32_t temp;
    uint32_t fwaddr = appxaddr;                    /* 当前写入的地址 */
    uint8_t *dfu = appbuf;

    for (t = 0; t < appsize; t += 4)
    {
        temp = (uint32_t)dfu[3] << 24;
        temp |= (uint32_t)dfu[2] << 16;
        temp |= (uint32_t)dfu[1] << 8;
        temp |= (uint32_t)dfu[0];
        dfu += 4;                                  /* 偏移4个字节 */
        g_iapbuf[i++] = temp;

        if (i == 512)
        {
            i = 0;
            fmc_write_data(fwaddr, g_iapbuf, 512);
            fwaddr += 2048;                        /* 偏移2048  32 = 4 * 8  所以要乘以4 */
        }
    }

    if (i)
    {
        fmc_write_data(fwaddr, g_iapbuf, i);       /* 将最后的一些内容字节写进去 */
    }
}

/**
 * @brief       goto app( run APP)
 * @param       appxaddr : app addr
 * @retval      无
 */
void iap_load_app(uint32_t appxaddr)
{
	if(((*(__IO uint32_t*)appxaddr) & 0x2FFE0000 ) == 0x24000000)     /* check stacktop */
	{
		printf("goto APP\r\n");
		/* 用户代码区第二个字为程序开始地址(复位地址) */
		jump2app = (iapfun) * (volatile uint32_t *)(appxaddr + 4);

		/* init stack/heap point (user program first 4 byte save stacktop point addr */
		sys_msr_msp(*(volatile uint32_t *)appxaddr);

		/* goto APP */
		jump2app();
		while(1);
	}
}









