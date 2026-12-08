// encoding UTF-8
/******************************************************************************
 * 模块：app_sensor_test
 * 职责：传感器功能测试（编译开关见 user_config.h 的 SENSOR_TEST_MODE）
 *   模式 1：一直读 0x0020/0x0021 硬件/固件版本号，验证 TTL 段通信
 *   模式 2：唤醒测试（上电唤醒一次，之后不再唤醒地读，看是否还活着）
 *   模式 3：一直读 0x000E~0x0011 并打印液位/温度/电导率/TDS
 *   模式 4：上位机联调（不轮询传感器，缓存填固定测试值，由 485 从站返回）
 * 打印格式（供 PC 工具解析，单位都是 ×10 整数）：
 *   DATA level=1 temp=253 cond=1234 tds=100 ok=1 ms=35
 *   VER hw=42 fw=1 ok=1
 *   WAKE ok=1 ms=213 need=0
 * 注意：打印走 485（UART0），传感器在 UART1，两者不冲突；但连了上位机时
 *       打印会和 Modbus 帧抢同一根 485，所以模式 1~3 只做"打印自测"
 ******************************************************************************/

#include "app_sensor_test.h"
#include "../bsp/bsp_uart1.h"
#include "../bsp/bsp_tick.h"
#include "../common/crc16.h"
#include "app_sensor.h"
#include "../../user_config.h"
#include <stdio.h>

#if USER_DEBUG_LOG_ENABLE && (SENSOR_TEST_MODE != 0)

#define TEST_STATE_IDLE        0u
#define TEST_STATE_WAKE_WAIT   1u
#define TEST_STATE_RESP_WAIT   2u

#define TEST_VERSION_START     0x0020u
#define TEST_VERSION_COUNT     2u
#define TEST_DATA_START        0x000Eu
#define TEST_DATA_COUNT        4u

#define TEST_START_DELAY_MS    1000u
#define TEST_PERIOD_MS         1000u
#define TEST_WAKE_BYTE         0x8Fu

static uint8  test_state;
static uint32 test_deadline;
static uint32 test_next_tick;
static uint32 test_send_tick;
static uint8  test_retry;
#if (SENSOR_TEST_MODE == 2)
static uint8  test_need_wake;
#endif

#if (SENSOR_TEST_MODE != 4)
/**
 * @brief  时间到判断（32 位回绕安全）
 */
static uint8 test_time_reached(uint32 deadline)
{
    return ((int32)(bsp_tick_ms() - deadline) >= 0) ? 1u : 0u;
}

/**
 * @brief  发一帧 0x03 读传感器寄存器（测试用，直接组帧）
 */
static void test_send_read(uint16 start_address, uint8 register_count)
{
    uint8  request[8];
    uint16 crc_value;

    printf(">READ\r\n");

    request[0] = SENSOR_MODBUS_ADDR;
    request[1] = 0x03u;
    request[2] = (uint8)((start_address >> 8) & 0xFFu);
    request[3] = (uint8)(start_address & 0xFFu);
    request[4] = 0x00u;
    request[5] = register_count;

    crc_value = crc16_modbus(request, 6u);
    request[6] = (uint8)(crc_value & 0xFFu);
    request[7] = (uint8)((crc_value >> 8) & 0xFFu);

    test_send_tick = bsp_tick_ms();
    test_deadline = test_send_tick + SENSOR_RESP_TIMEOUT_MS;
    test_state = TEST_STATE_RESP_WAIT;
    bsp_uart1_send(request, 8u);
}

#if (SENSOR_TEST_MODE != 4) && (SENSOR_TEST_MODE != 5)
/**
 * @brief  解析 0x03 应答（CRC 已由 receiver 校验）
 * @return 1 = 格式对
 */
static uint8 test_parse_values(const uint8 *frame, uint8 length,
                               uint16 *values, uint8 value_count)
{
    uint8 index;
    uint8 data_bytes;

    data_bytes = (uint8)(value_count * 2u);
    if (length != (uint8)(5u + data_bytes)) {
        return 0u;
    }
    if (frame[0] != SENSOR_MODBUS_ADDR) {
        return 0u;
    }
    if (frame[1] != 0x03u) {
        return 0u;
    }
    if (frame[2] != data_bytes) {
        return 0u;
    }

    for (index = 0u; index < value_count; index++) {
        values[index] = (uint16)(((uint16)frame[3u + (index * 2u)] << 8) |
                                 frame[4u + (index * 2u)]);
    }
    return 1u;
}
#endif /* SENSOR_TEST_MODE != 4/5 */
#endif /* SENSOR_TEST_MODE != 4 */

#if (SENSOR_TEST_MODE != 4) && (SENSOR_TEST_MODE != 5)
/**
 * @brief  发唤醒字节 0x8F
 */
static void test_send_wake(void)
{
    uint8 wake_byte;

    printf(">WAKE\r\n");
    wake_byte = TEST_WAKE_BYTE;
    bsp_uart1_send(&wake_byte, 1u);
}
#endif

#if (SENSOR_TEST_MODE == 1)
/**
 * @brief  模式 1：读版本号并打印
 */
static void test_handle_version(const uint8 *frame, uint8 length)
{
    uint16 values[2];

    if (test_parse_values(frame, length, values, TEST_VERSION_COUNT) == 0u) {
        return;
    }
    printf("VER hw=%d fw=%d ok=1\r\n", (int)values[0], (int)values[1]);
    test_state = TEST_STATE_IDLE;
    test_next_tick = bsp_tick_ms() + TEST_PERIOD_MS;
}
#endif

#if ((SENSOR_TEST_MODE == 2) || (SENSOR_TEST_MODE == 3))
/**
 * @brief  模式 2/3：读数据并打印液位/温度/电导率/TDS
 */
static void test_handle_data(const uint8 *frame, uint8 length)
{
    uint16 values[TEST_DATA_COUNT];
    int16  temperature;
    uint16 conductivity;
    uint16 tds;
    uint8  level;
    uint16 cost_ms;

    if (test_parse_values(frame, length, values, TEST_DATA_COUNT) == 0u) {
        return;
    }

    level        = (uint8)(values[0] & 0x0001u);
    temperature  = (int16)values[1];
    tds          = values[2];
    conductivity = values[3];
    cost_ms      = (uint16)(bsp_tick_ms() - test_send_tick);

    app_sensor_apply_measurement(temperature, conductivity, tds, level);

#if (SENSOR_TEST_MODE == 2)
    printf("WAKE ok=1 ms=%d need=%d\r\n", (int)cost_ms, (int)test_need_wake);
#else
    printf("DATA level=%d temp=%d cond=%d tds=%d ok=1 ms=%d\r\n",
           (int)level, (int)temperature, (int)conductivity, (int)tds,
           (int)cost_ms);
#endif

    test_state = TEST_STATE_IDLE;
    test_next_tick = bsp_tick_ms() + TEST_PERIOD_MS;
}
#endif

/**
 * @brief  初始化（按模式准备首帧/测试值）
 */
void app_sensor_test_init(void)
{
    test_state = TEST_STATE_IDLE;
    test_retry = 0u;
    test_next_tick = bsp_tick_ms() + TEST_START_DELAY_MS;
    test_deadline = test_next_tick;
    test_send_tick = test_next_tick;

    printf("\r\nSENSOR TEST MODE=%d\r\n", (int)SENSOR_TEST_MODE);
    printf("INIT tick=%d\r\n", (int)bsp_tick_ms());

#if (SENSOR_TEST_MODE == 5)
    printf("UART1 LOOPBACK: short P13/P12, no sensor\r\n");
#elif (SENSOR_TEST_MODE == 4)
    /* 不接传感器：填固定测试值，让上位机读到稳定数据，专测 485 协议 */
    app_sensor_apply_measurement(253, 1234, 100u, 1u);
    printf("TEST DATA loaded: temp=253 cond=1234 level=1\r\n");
    /* 0 字节发送：模式 4 不接传感器，但保持 UART1 驱动参与链接（否则 BL51 L16） */
    {
        uint8 no_sensor_data;
        no_sensor_data = 0u;
        bsp_uart1_send(&no_sensor_data, 0u);
    }
#elif (SENSOR_TEST_MODE == 2)
    test_need_wake = 0u;
    printf("WAKE once, then poll without wake (low-power: expect need=1)\r\n");
    test_send_wake();
    test_state = TEST_STATE_WAKE_WAIT;
    test_deadline = bsp_tick_ms() + SENSOR_WAKE_WAIT_MS;
#elif (SENSOR_TEST_MODE == 3)
    printf("POLL each cycle: wake 200ms then read data\r\n");
#endif
}

#if (SENSOR_TEST_MODE != 4)
/**
 * @brief  应答超时处理：先重试，再按模式打印/恢复
 */
static void test_handle_resp_timeout(uint32 now)
{
    if (test_time_reached(test_deadline) == 0u) {
        return;
    }

    if (test_retry < SENSOR_RETRY_MAX) {
        test_retry++;
#if (SENSOR_TEST_MODE == 2) || (SENSOR_TEST_MODE == 5)
        /* 模式 2 专门测"不唤醒会不会睡"；模式 5 是回环，都不重新唤醒 */
        test_send_read(TEST_DATA_START, TEST_DATA_COUNT);
#elif (SENSOR_TEST_MODE == 1)
        test_send_wake();
        test_deadline = now + SENSOR_WAKE_WAIT_MS;
        test_state = TEST_STATE_WAKE_WAIT;
#else
        test_send_wake();
        test_deadline = now + SENSOR_WAKE_WAIT_MS;
        test_state = TEST_STATE_WAKE_WAIT;
#endif
        return;
    }

    /* 本次失败：打印 + 下一周期 */
#if (SENSOR_TEST_MODE == 1)
    printf("VER ok=0\r\n");
    test_state = TEST_STATE_IDLE;
    test_next_tick = now + TEST_PERIOD_MS;
#elif (SENSOR_TEST_MODE == 2)
    printf("WAKE ok=0 need=1\r\n");
    test_need_wake = 1u;
    test_send_wake();
    test_deadline = now + SENSOR_WAKE_WAIT_MS;
    test_state = TEST_STATE_WAKE_WAIT;
#elif (SENSOR_TEST_MODE == 5)
    printf("LOOP ok=0\r\n");
    test_state = TEST_STATE_IDLE;
    test_next_tick = now + TEST_PERIOD_MS;
#else
    printf("DATA ok=0\r\n");
    test_state = TEST_STATE_IDLE;
    test_next_tick = now + TEST_PERIOD_MS;
#endif
}

#endif
/**
 * @brief  任务（主循环调用）
 */
void app_sensor_test_task(void)
{
#if (SENSOR_TEST_MODE == 4)
    return;                     /* 模式 4 只做从站，不轮询传感器 */
#else
    uint32 now;

    now = bsp_tick_ms();

    switch (test_state) {
    case TEST_STATE_IDLE:
        if (test_time_reached(test_next_tick) == 0u) {
            break;
        }
#if (SENSOR_TEST_MODE == 1)
        test_retry = 0u;
        test_send_wake();
        test_deadline = now + SENSOR_WAKE_WAIT_MS;
        test_state = TEST_STATE_WAKE_WAIT;
#elif (SENSOR_TEST_MODE == 2)
        /* 上电后第一次唤醒在 init 里做了；之后每次直接读，不唤醒 */
        test_retry = 0u;
        test_send_read(TEST_DATA_START, TEST_DATA_COUNT);
#elif (SENSOR_TEST_MODE == 5)
        test_retry = 0u;
        test_send_read(TEST_DATA_START, TEST_DATA_COUNT);
#else
        test_retry = 0u;
        test_send_wake();
        test_deadline = now + SENSOR_WAKE_WAIT_MS;
        test_state = TEST_STATE_WAKE_WAIT;
#endif
        break;

    case TEST_STATE_WAKE_WAIT:
        if (test_time_reached(test_deadline) != 0u) {
            test_retry = 0u;
#if (SENSOR_TEST_MODE == 1)
            test_send_read(TEST_VERSION_START, TEST_VERSION_COUNT);
#else
            test_send_read(TEST_DATA_START, TEST_DATA_COUNT);
#endif
        }
        break;

    case TEST_STATE_RESP_WAIT:
        test_handle_resp_timeout(now);
        break;

    default:
        test_state = TEST_STATE_IDLE;
        test_next_tick = now;
        break;
    }
#endif /* SENSOR_TEST_MODE == 4 */
}

#if (SENSOR_TEST_MODE != 4)
/**
 * @brief  处理传感器应答帧
 */
void app_sensor_test_handle_frame(const uint8 *frame, uint8 length)
{
    if (test_state != TEST_STATE_RESP_WAIT) {
        return;
    }

#if (SENSOR_TEST_MODE == 1)
    test_handle_version(frame, length);
#elif (SENSOR_TEST_MODE == 5)
    printf("LOOP ok=1 len=%d b0=%d\r\n", (int)length, (int)frame[0]);
    test_state = TEST_STATE_IDLE;
    test_next_tick = bsp_tick_ms() + TEST_PERIOD_MS;
#else
    test_handle_data(frame, length);
#endif
}
#endif /* SENSOR_TEST_MODE != 4 */

#endif /* USER_DEBUG_LOG_ENABLE && SENSOR_TEST_MODE != 0 */
