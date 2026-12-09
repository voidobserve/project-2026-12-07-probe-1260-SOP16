// encoding UTF-8
/******************************************************************************
 * 模块：app_slave
 * 职责：探头作为 Modbus RTU 从站（地址 PROBE_MODBUS_ADDR）的寄存器表与命令
 *        寄存器表见方案 v0.2 第 4.2 节（0x0000~0x000A、0x0020、0x0100~0x0121）
 * 上下文：main 收到 UART1 完整帧后调用 app_slave_handle_frame()
 * 依赖：app_sensor、transmitter、bsp_uart0（调试状态位）、user_config
 ******************************************************************************/

#ifndef __APP_SLAVE_H__
#define __APP_SLAVE_H__

#include "include.h"

/* 寄存器地址 */
#define SLAVE_REG_DEVICE_ID       0x0000u   /* 保留寄存器：恒 0，不暴露芯片型号 */
#define SLAVE_REG_VERSION         0x0001u
#define SLAVE_REG_STATUS          0x0002u
#define SLAVE_REG_FAULT           0x0003u
#define SLAVE_REG_TEMPERATURE     0x0004u
#define SLAVE_REG_CONDUCTIVITY    0x0005u
#define SLAVE_REG_TDS             0x0006u
#define SLAVE_REG_LEVEL           0x0007u
#define SLAVE_REG_SAMPLE_COUNT    0x0008u
#define SLAVE_REG_POLL_PERIOD     0x0009u
#define SLAVE_REG_SENSOR_ADDR     0x000Au
#define SLAVE_REG_COMMAND         0x0020u
#define SLAVE_REG_MIRROR_BASE     0x0100u
#define SLAVE_REG_MIRROR_END      0x0121u

/* 状态位 */
#define SLAVE_STATUS_DATA_VALID   0x0001u
#define SLAVE_STATUS_SENSOR_FAULT 0x0002u
#define SLAVE_STATUS_DEBUG_MODE   0x0004u

/* 命令字（写 SLAVE_REG_COMMAND） */
#define SLAVE_COMMAND_NONE        0x0000u
#define SLAVE_COMMAND_SAMPLE      0x0001u
#define SLAVE_COMMAND_CLEAR       0x0002u

void app_slave_init(void);
void app_slave_handle_frame(const uint8 *frame, uint8 length);

#endif /* __APP_SLAVE_H__ */
