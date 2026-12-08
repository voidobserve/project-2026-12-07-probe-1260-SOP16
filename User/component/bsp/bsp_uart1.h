// encoding UTF-8
/******************************************************************************
 * 模块：bsp_uart1
 * 职责：UART1 驱动（9600 8N1，P12=TX / P13=RX，接传感器 TTL）
 * 实测：2026-12-08 按实物对调（传感器 TX→P13、RX→P12）
 *        接收走环形缓冲；发送阻塞式逐字节
 * 上下文：接收在 UART1 中断里搬字节；发送由 app_sensor 在主循环调用
 * 依赖：include.h、bsp_ring.h、user_config.h
 ******************************************************************************/

#ifndef __BSP_UART1_H__
#define __BSP_UART1_H__

#include "include.h"

void  bsp_uart1_init(void);

/* 从环形缓冲取一个字节：1 = 取到，0 = 空 */
uint8 bsp_uart1_get_byte(uint8 *value);

/* 向传感器发送一帧 */
void  bsp_uart1_send(const uint8 *payload, uint8 length);

#endif /* __BSP_UART1_H__ */
