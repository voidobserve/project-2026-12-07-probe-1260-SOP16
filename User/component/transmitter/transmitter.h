// encoding UTF-8
/******************************************************************************
 * 模块：transmitter
 * 职责：Modbus RTU 从站应答组帧（0x03 读 / 0x06 写回显 / 异常应答）+ CRC
 *        组好后经 bsp_uart0_send() 发到 485 总线
 * 上下文：主循环调用（发送是阻塞的，一帧 <25 ms）
 * 依赖：include.h、bsp_uart1.h、crc16.h、user_config.h
 ******************************************************************************/

#ifndef __TRANSMITTER_H__
#define __TRANSMITTER_H__

#include "include.h"

/* 0x03 应答：slave + 0x03 + byte_count + 数据 + CRC */
uint8 transmitter_reply_read(uint8 slave, const uint16 *registers,
                             uint8 register_count);

/* 0x06 应答：原样回显 8 字节 */
uint8 transmitter_reply_write(uint8 slave, uint16 address, uint16 value);

/* 异常应答：功能码 | 0x80 + 异常码 + CRC */
uint8 transmitter_reply_exception(uint8 slave, uint8 function,
                                  uint8 exception_code);

#endif /* __TRANSMITTER_H__ */
