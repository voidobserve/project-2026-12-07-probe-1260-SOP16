// encoding UTF-8
/******************************************************************************
 * 模块：bsp_uart0
 * 职责：UART0 驱动（9600 8N1，P11=TX / P02=RX，经 SP3485 接主板）
 *        半双工：发送前把 P00 拉高，发完再拉低；接收走环形缓冲
 *        调试打印也走这个口（printf 从 485 端看），此时 P00 常高（只发不收）
 * 上下文：接收在 UART0 中断里搬字节，解析在主循环
 * 依赖：include.h、bsp_ring.h、bsp_pin.h、bsp_tick.h、user_config.h
 ******************************************************************************/

#ifndef __BSP_UART0_H__
#define __BSP_UART0_H__

#include "include.h"
#include "../../user_config.h"

void  bsp_uart0_init(void);

/* 从环形缓冲取一个字节：1 = 取到，0 = 空 */
uint8 bsp_uart0_get_byte(uint8 *value);

/* 向 485 总线发送一帧（内部处理 DE 方向时序） */
void  bsp_uart0_send(const uint8 *payload, uint8 length);

#if USER_DEBUG_LOG_ENABLE
/* 调试 printf 专用：直接写 UART0（调试模式下 P00 常高，485 端可见） */
void  bsp_uart0_send_byte_bypass(uint8 value);
#endif

#endif /* __BSP_UART0_H__ */
