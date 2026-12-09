// encoding UTF-8
/******************************************************************************
 * 模块：app_sensor
 * 职责：传感器轮询状态机（见 app_sensor.h）
 * 时序：0x8F -> 200 ms -> 0x03 请求（8 字节）-> 等 15 字节应答（500 ms 超时）
 * 实测（2026-12-08）：传感器为低功耗版本，会休眠；每次采集前都必须 0x8F 唤醒 + 等 200 ms 再查询，
 *       应答约 205~240 ms。失败重试时同样"重新唤醒"，否则传感器已睡、再发查询只会白等。
 *       重试 SENSOR_RETRY_MAX 次仍失败置故障码 1，下一周期再试
 * 注意：全程非阻塞（用 tick 判超时），主循环照常服务 485 从站与喂狗
 ******************************************************************************/

#include "app_sensor.h"
#include "../bsp/bsp_uart1.h"
#include "../bsp/bsp_tick.h"
#include "../common/crc16.h"
#include "../../user_config.h"

/* 传感器关键寄存器（见传感器手册） */
#define SENSOR_REG_LEVEL           0x0Eu
#define SENSOR_REG_TEMPERATURE     0x0Fu
#define SENSOR_REG_TDS             0x10u
#define SENSOR_REG_CONDUCTIVITY    0x11u
#define SENSOR_REG_CONDUCTANCE     0x12u

/* 一次读 5 个寄存器：0x000E ~ 0x0012 */
#define SENSOR_READ_START          0x000Eu
#define SENSOR_READ_COUNT          5u

/* 应答帧：地址1 + 功能码1 + 字节数1 + 数据10 + CRC2 = 15 */
#define SENSOR_RESPONSE_LENGTH     15u
#define SENSOR_RESPONSE_DATA_OFFSET 3u
#define SENSOR_MIRROR_SIZE         0x22u

/* 状态机 */
#define SENSOR_STATE_IDLE          0u
#define SENSOR_STATE_WAKE_WAIT     1u
#define SENSOR_STATE_RESPONSE_WAIT 2u

/* 故障码 */
#define SENSOR_FAULT_NONE          0u
#define SENSOR_FAULT_NO_RESPONSE   1u
#define SENSOR_FAULT_BAD_FRAME     2u

static uint16 xdata sensor_mirror[SENSOR_MIRROR_SIZE];
static uint8  sensor_state;
static uint32 sensor_deadline_tick;
static uint32 sensor_next_poll_tick;
static uint32 sensor_cycle_start_tick;   /* 本轮采集开始时刻（固定 1 s 节拍用） */
static uint8  sensor_retry_count;
static uint8  sensor_data_valid;
static uint8  sensor_fault_code;
static uint8  sensor_sample_requested;
static uint16 sensor_sample_count;

/**
 * @brief  判断 tick 是否已到（32 位回绕安全）
 */
#if !(USER_DEBUG_LOG_ENABLE && (SENSOR_TEST_MODE != 0))
static uint8 app_sensor_time_reached(uint32 deadline_tick)
{
    return ((int32)(bsp_tick_ms() - deadline_tick) >= 0) ? 1u : 0u;
}

/**
 * @brief  发一帧 0x03 读传感器寄存器
 */
static void app_sensor_send_request(void)
{
    uint8  request[8];
    uint16 crc_value;

    request[0] = SENSOR_MODBUS_ADDR;
    request[1] = 0x03u;
    request[2] = (uint8)((SENSOR_READ_START >> 8) & 0xFFu);
    request[3] = (uint8)(SENSOR_READ_START & 0xFFu);
    request[4] = 0x00u;
    request[5] = (uint8)SENSOR_READ_COUNT;

    crc_value = crc16_modbus(request, 6u);
    request[6] = (uint8)(crc_value & 0xFFu);          /* CRC 低字节先发 */
    request[7] = (uint8)((crc_value >> 8) & 0xFFu);

    bsp_uart1_send(request, 8u);
}

/**
 * @brief  开始一次采样（低功耗传感器必须每次先唤醒）
 * @note   重试次数由调用方维护，本函数不清零（否则会无限重试）
 */
static void app_sensor_start_sample(void)
{
#if (SENSOR_WAKE_ENABLE != 0)
    uint8 wake_byte = 0x8Fu;

    bsp_uart1_send(&wake_byte, 1u);
    sensor_state = SENSOR_STATE_WAKE_WAIT;
    sensor_deadline_tick = bsp_tick_ms() + SENSOR_WAKE_WAIT_MS;
#else
    app_sensor_send_request();
    sensor_state = SENSOR_STATE_RESPONSE_WAIT;
    sensor_deadline_tick = bsp_tick_ms() + SENSOR_RESP_TIMEOUT_MS;
#endif
}

#endif
/**
 * @brief  初始化轮询模块
 */
void app_sensor_init(void)
{
    uint8 index;

    for (index = 0u; index < SENSOR_MIRROR_SIZE; index++) {
        sensor_mirror[index] = 0u;
    }

    sensor_state = SENSOR_STATE_IDLE;
    sensor_deadline_tick = 0u;
    sensor_cycle_start_tick = bsp_tick_ms();
    sensor_next_poll_tick = sensor_cycle_start_tick;
    sensor_retry_count = 0u;
    sensor_data_valid = 0u;
    sensor_fault_code = SENSOR_FAULT_NONE;
    sensor_sample_requested = 0u;
    sensor_sample_count = 0u;
}

#if !(USER_DEBUG_LOG_ENABLE && (SENSOR_TEST_MODE != 0))
/**
 * @brief  按固定 1 s 节拍安排下一次轮询
 * @note   以"本轮开始时刻 + 周期"为准，而不是"收到应答后再 +1 s"；
 *         若本轮已超时（重试用时超过周期），立即开始下一轮。
 */
static void app_sensor_schedule_next_poll(void)
{
    uint32 now = bsp_tick_ms();
    uint32 next = sensor_cycle_start_tick + SENSOR_POLL_PERIOD_MS;

    if ((int32)(next - now) <= 0) {
        next = now;
    }
    sensor_next_poll_tick = next;
}

/**
 * @brief  主循环任务：推进轮询状态机（非阻塞）
 */
void app_sensor_task(void)
{
    switch (sensor_state) {
    case SENSOR_STATE_IDLE:
        if (sensor_sample_requested != 0u) {
            sensor_sample_requested = 0u;
            sensor_retry_count = 0u;
            sensor_cycle_start_tick = bsp_tick_ms();
            app_sensor_start_sample();
            return;
        }
        if (app_sensor_time_reached(sensor_next_poll_tick) != 0u) {
            sensor_retry_count = 0u;
            sensor_cycle_start_tick = bsp_tick_ms();
            app_sensor_start_sample();
        }
        break;

    case SENSOR_STATE_WAKE_WAIT:
        if (app_sensor_time_reached(sensor_deadline_tick) == 0u) {
            return;
        }
        app_sensor_send_request();
        sensor_state = SENSOR_STATE_RESPONSE_WAIT;
        sensor_deadline_tick = bsp_tick_ms() + SENSOR_RESP_TIMEOUT_MS;
        break;

    case SENSOR_STATE_RESPONSE_WAIT:
        if (app_sensor_time_reached(sensor_deadline_tick) == 0u) {
            return;
        }
        if (sensor_retry_count < SENSOR_RETRY_MAX) {
            sensor_retry_count++;
            app_sensor_start_sample();   /* 低功耗：重试也要重新唤醒 */
        } else {
            /* 通信中断：只清"数据有效"标志，sensor_mirror 保留最后一次有效值 */
            sensor_fault_code = SENSOR_FAULT_NO_RESPONSE;
            sensor_data_valid = 0u;
            sensor_state = SENSOR_STATE_IDLE;
            app_sensor_schedule_next_poll();
        }
        break;

    default:
        sensor_state = SENSOR_STATE_IDLE;
        break;
    }
}
/**
 * @brief  收到应答但格式不对：记帧错故障，等超时走重试
 */
static void app_sensor_mark_bad_frame(void)
{
    sensor_fault_code = SENSOR_FAULT_BAD_FRAME;
}

/**
 * @brief  处理传感器应答帧（由 main 从 UART0 收帧后送进来）
 * @param  frame  : 整帧（含 CRC）
 * @param  length : 字节数
 */
void app_sensor_handle_frame(const uint8 *frame, uint8 length)
{
    uint8  index;
    uint16 register_value;

    if (sensor_state != SENSOR_STATE_RESPONSE_WAIT) {
        return;
    }
    if (length != SENSOR_RESPONSE_LENGTH) {
        app_sensor_mark_bad_frame();
        return;
    }
    if (frame[0] != SENSOR_MODBUS_ADDR) {
        app_sensor_mark_bad_frame();
        return;
    }
    if (frame[1] != 0x03u) {
        app_sensor_mark_bad_frame();
        return;
    }
    if (frame[2] != (uint8)(SENSOR_READ_COUNT * 2u)) {
        app_sensor_mark_bad_frame();
        return;
    }

    for (index = 0u; index < SENSOR_READ_COUNT; index++) {
        register_value  = (uint16)frame[SENSOR_RESPONSE_DATA_OFFSET + (index * 2u)];
        register_value  = (uint16)(register_value << 8);
        register_value |= (uint16)frame[SENSOR_RESPONSE_DATA_OFFSET +
                                      (index * 2u) + 1u];
        sensor_mirror[SENSOR_READ_START + index] = register_value;
    }

    /* 只做原始换算，不做量程判断：超范围由显示板显示 "--" 处理 */
    sensor_data_valid = 1u;
    sensor_fault_code = SENSOR_FAULT_NONE;
    sensor_sample_count++;
    sensor_state = SENSOR_STATE_IDLE;
    app_sensor_schedule_next_poll();
}

#endif
/**
 * @brief  立即采样一次（命令 0x0001）
 */
void app_sensor_request_sample(void)
{
    sensor_sample_requested = 1u;
}

/**
 * @brief  清故障码与采集计数（命令 0x0002）
 */
void app_sensor_clear_fault(void)
{
    sensor_fault_code = SENSOR_FAULT_NONE;
    sensor_data_valid = 0u;
    sensor_sample_count = 0u;
}

uint8 app_sensor_is_data_valid(void)
{
    return sensor_data_valid;
}

uint8 app_sensor_fault_code(void)
{
    return sensor_fault_code;
}

int16 app_sensor_temperature_x10(void)
{
    return (int16)sensor_mirror[SENSOR_REG_TEMPERATURE];
}

uint16 app_sensor_conductivity_x10(void)
{
    return sensor_mirror[SENSOR_REG_CONDUCTIVITY];
}

uint16 app_sensor_tds_x10(void)
{
    return sensor_mirror[SENSOR_REG_TDS];
}

uint8 app_sensor_level(void)
{
    return (uint8)(sensor_mirror[SENSOR_REG_LEVEL] & 0x0001u);
}

uint16 app_sensor_sample_count(void)
{
    return sensor_sample_count;
}

uint16 app_sensor_sensor_register(uint8 index)
{
    if (index >= SENSOR_MIRROR_SIZE) {
        return 0u;
    }
    return sensor_mirror[index];
}

/**
 * @brief  把一次测量写入缓存（测试模式用；量产走 handle_frame 内部写）
 */
#if USER_DEBUG_LOG_ENABLE && ((SENSOR_TEST_MODE == 2) || (SENSOR_TEST_MODE == 3) || (SENSOR_TEST_MODE == 4))
void app_sensor_apply_measurement(int16 temperature_x10, uint16 conductivity_x10,
                                  uint16 tds_x10, uint8 level)
{
    sensor_mirror[SENSOR_REG_LEVEL]        = (uint16)(level & 0x0001u);
    sensor_mirror[SENSOR_REG_TEMPERATURE]  = (uint16)temperature_x10;
    sensor_mirror[SENSOR_REG_TDS]          = tds_x10;
    sensor_mirror[SENSOR_REG_CONDUCTIVITY] = conductivity_x10;

    sensor_data_valid = 1u;
    sensor_fault_code = SENSOR_FAULT_NONE;
    sensor_sample_count++;
}
#endif





