// encoding UTF-8
/******************************************************************************
 * 模块：bsp_pin
 * 职责：引脚映射与 485 方向控制（换板只改这里）
 * 上下文：上电初始化最先调用 bsp_pin_init()，保证 485 默认处于接收
 * 依赖：include.h
 ******************************************************************************/

#ifndef __BSP_PIN_H__
#define __BSP_PIN_H__

#include "include.h"

/* ------------------------------------------------------------ 引脚映射 */
/* TX8C1260SO16 探头板（见工程根 脚位和功能.md） */
#define PIN_UART0_TX        P13   /* UART0_TX -> 传感器 RX */
#define PIN_UART0_RX        P12   /* UART0_RX <- 传感器 TX */
#define PIN_UART1_TX        P11   /* UART1_TX -> SP3485 DI */
#define PIN_UART1_RX        P02   /* UART1_RX <- SP3485 RO */
#define PIN_485_DIR         P00   /* SP3485 RE#/DE：低 = 收（默认），高 = 发 */

/* 485 方向电平 */
#define BSP_485_DIR_RX      0u
#define BSP_485_DIR_TX      1u

void bsp_pin_init(void);
void bsp_pin_485_direction(uint8 direction);

#endif /* __BSP_PIN_H__ */
