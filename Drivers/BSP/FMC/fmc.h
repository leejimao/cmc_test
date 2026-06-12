#ifndef __FMC_H
#define __FMC_H

#include "./SYSTEM/sys/sys.h"


#define FMC_START_ADDRESS    0x08020000             /* FMC起始地址 */
#define FMC_END_ADDRESS      0x083C0000             /* FMC结束地址 */
#define FLAG_PAGE_SIZE       0x1000
/******************************************************************************************/

void fmc_all_flags_clear(void);                                           /* 清除所有FMC标志 */
void fmc_write_data(uint32_t address, uint32_t *pbuf, uint32_t length);   /* 从指定地址开始,写入指定长度的数据 */
void fmc_read_data(uint32_t address, uint32_t *pbuf, uint32_t length);    /* 从指定地址开始,读出指定长度的数据 */

void fmc_test_write(uint32_t waddr, uint32_t wdata);                      /* 测试写数据 */
uint32_t fmc_test_read(uint32_t raddr);                                   /* 测试读数据 */
void test_get_tcm_size(void);                                             /* 获取共享RAM中的ITCM、DTCM大小 */
void fmc_erase_data(uint32_t addr, uint16_t data_lengh);

#endif






