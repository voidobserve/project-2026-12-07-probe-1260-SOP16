// encoding UTF-8
/******************************************************************************
 * 模块：app_sensor_test
 * 职责：传感器功能测试（只有 USER_DEBUG_LOG_ENABLE=1 且 SENSOR_TEST_MODE!=0 时编译）
 *   模式 1：一直读 0x0020/0x0021 硬件/固件版本号，验证 TTL 段通信
 *   模式 2：唤醒测试（上电唤醒一次，之后不再唤醒地读，看是否还活着）
 *   模式 3：一直读 0x000E~0x0011 并打印液位/温度/电导率/TDS
 *   模式 4：上位机联调（不轮询传感器，缓存填固定测试值，由 485 从站返回）
 * 打印格式（供 PC 工具解析，单位都是 ×10 整数）：
 *   DATA level=1 temp=253 cond=1234 tds=100 ok=1 ms=35
 *   VER hw=42 fw=1 ok=1
 *   WAKE ok=1 ms=213 need=0
 ******************************************************************************/

#ifndef __APP_SENSOR_TEST_H__
#define __APP_SENSOR_TEST_H__

#include "include.h"

void app_sensor_test_init(void);
void app_sensor_test_task(void);
void app_sensor_test_handle_frame(const uint8 *frame, uint8 length);

#endif /* __APP_SENSOR_TEST_H__ */
