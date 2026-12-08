// encoding UTF-8
/******************************************************************************
 * 模块：app_sensor
 * 职责：传感器侧 Modbus 主站轮询（非阻塞状态机）
 *        周期到 -> 发 0x8F 唤醒 -> 等 200 ms -> 发 0x03 读 0x000E~0x0012
 *        -> 等应答 -> 校验格式 -> 更新寄存器镜像/测量缓存 -> 回到空闲
 * 上下文：app_sensor_task() 在主循环调用；应答帧由 main 收帧后送进来
 * 依赖：bsp_uart0、bsp_tick、crc16、user_config
 ******************************************************************************/

#ifndef __APP_SENSOR_H__
#define __APP_SENSOR_H__

#include "include.h"
#include "../../user_config.h"

void  app_sensor_init(void);
void  app_sensor_task(void);
void  app_sensor_handle_frame(const uint8 *frame, uint8 length);

/* 命令入口（由 app_slave 调用）：立即采样 / 清故障 */
void  app_sensor_request_sample(void);
void  app_sensor_clear_fault(void);

/* 测量缓存访问（寄存器镜像里的最近一次有效值） */
uint8  app_sensor_is_data_valid(void);
uint8  app_sensor_fault_code(void);
int16  app_sensor_temperature_x10(void);     /* 0x000F，×10 ℃，有符号 */
uint16 app_sensor_conductivity_x10(void);    /* 0x0011，×10 µS/cm */
uint16 app_sensor_tds_x10(void);             /* 0x0010，×10 ppm */
uint8  app_sensor_level(void);               /* 0x000E，0=无水 1=有水 */
uint16 app_sensor_sample_count(void);
uint16 app_sensor_sensor_register(uint8 index);  /* 传感器 0x0000+n 镜像 */

/* 测试模式写入测量缓存（只有调试版编译；量产走 app_sensor 内部逻辑） */
#if USER_DEBUG_LOG_ENABLE && ((SENSOR_TEST_MODE == 2) || (SENSOR_TEST_MODE == 3) || (SENSOR_TEST_MODE == 4))
void app_sensor_apply_measurement(int16 temperature_x10, uint16 conductivity_x10,
                                  uint16 tds_x10, uint8 level);
#endif

#endif /* __APP_SENSOR_H__ */


