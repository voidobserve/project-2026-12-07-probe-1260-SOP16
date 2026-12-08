// encoding UTF-8
/******************************************************************************
 * 模块：receiver
 * 职责：串口收帧解析（每个口一个实例）：字节 -> 帧缓冲 -> 3.5 字符判帧
 *        -> 长度检查 -> CRC 校验 -> 交上层取帧
 * 上下文：receiver_poll() 在主循环调用；缓冲由调用者静态分配
 * 依赖：include.h、bsp_uart0/1.h、bsp_tick.h、crc16.h
 ******************************************************************************/

#ifndef __RECEIVER_H__
#define __RECEIVER_H__

#include "include.h"

#define RECEIVER_PORT_UART0    0u   /* 485 口（主板） */
#define RECEIVER_PORT_UART1    1u   /* 传感器口 */

typedef struct {
    uint8  *buffer;              /* 帧缓冲（由调用者提供，长度 >= RECEIVER_FRAME_MAX） */
    uint8   length;              /* 当前已收字节数 */
    uint32  last_byte_tick;      /* 最后一个字节到达时刻（ms） */
    uint8   port;                /* RECEIVER_PORT_UART0 / UART1 */
    uint8   frame_ready;         /* 1 = 有一帧完整且 CRC 正确的帧待取 */
    uint8   overflow;            /* 超长/溢出丢弃计数（调试用） */
} receiver_t;

void  receiver_init(receiver_t *rx, uint8 port, uint8 *buffer);
void  receiver_poll(receiver_t *rx);
uint8 receiver_take_frame(receiver_t *rx, uint8 *frame, uint8 *length);

#endif /* __RECEIVER_H__ */
