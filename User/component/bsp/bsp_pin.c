// encoding UTF-8
/******************************************************************************
 * 模块：bsp_pin
 * 职责：上电先确定 485 方向为接收；其它引脚方向由各 bsp_uart 初始化负责
 * 注意：P00 没有外部下拉，上电默认电平不确定，必须最先拉低
 ******************************************************************************/

#include "bsp_pin.h"

/**
 * @brief  引脚初始化（上电第一步）
 * @note   只做"必须最先做"的事：把 485 方向脚配成输出并拉低
 */
void bsp_pin_init(void)
{
    P0_MD0 &= (uint8)~GPIO_P00_MODE_SEL(0x3);
    P0_MD0 |= GPIO_P00_MODE_SEL(0x1);   /* P00 普通输出 */
    FOUT_S00 = GPIO_FOUT_AF_FUNC;       /* P00 普通输出（485 方向） */
    PIN_485_DIR = BSP_485_DIR_RX;
}

/**
 * @brief  设置 485 方向
 * @param  direction : BSP_485_DIR_RX（收）/ BSP_485_DIR_TX（发）
 */
void bsp_pin_485_direction(uint8 direction)
{
    if (direction != BSP_485_DIR_RX) {
        PIN_485_DIR = 1;
    } else {
        PIN_485_DIR = 0;
    }
}
