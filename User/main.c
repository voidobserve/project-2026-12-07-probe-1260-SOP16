// encoding UTF-8
/**
 * @file    main.c
 * @brief   探头板主程序：初始化 bsp（引脚/节拍/两路串口）-> 主循环
 *          主循环：喂狗、两口收帧、传感器轮询状态机、Modbus 从站应答
 * @note    串口分配（2026-12-07 起）：
 *            UART0 = P11/P02，经 SP3485 接主板；正式版做 Modbus 从站，
 *                    调试版（USER_DEBUG_LOG_ENABLE=1）P00 常高、printf 从 485 端看；
 *            UART1 = P13/P12，接传感器 TTL，做 Modbus 主站轮询。
 *          不要调用 SDK debug.c 的 debug_init()/user_printf()：它们会把 UART1 配到 P30。
 */

#include "include.h"
#include <stdio.h>

#include "user_config.h"
#include "component/bsp/bsp_pin.h"
#include "component/bsp/bsp_tick.h"
#include "component/bsp/bsp_uart0.h"
#include "component/bsp/bsp_uart1.h"
#include "component/receiver/receiver.h"
#include "component/app/app_sensor.h"
#include "component/app/app_slave.h"
#if USER_DEBUG_LOG_ENABLE && (SENSOR_TEST_MODE != 0)
#include "component/app/app_sensor_test.h"
#endif

static receiver_t uart0_receiver;      /* 485（主板） */
static receiver_t uart1_receiver;      /* 传感器 */
static uint8 xdata uart0_frame_buffer[RECEIVER_FRAME_MAX];
static uint8 xdata uart1_frame_buffer[RECEIVER_FRAME_MAX];

#if USER_DEBUG_LOG_ENABLE
static const uint8 code debug_hex_digits[17] = "0123456789ABCDEF";

/**
 * @brief  printf 重定向：写 UART0（调试模式下从 485 端看）
 * @param  value : 待输出字符
 * @return 原字符（C51 printf 约定）
 */
char putchar(char value)
{
    bsp_uart0_send_byte_bypass((uint8)value);
    return value;
}

/**
 * @brief  打印一帧收到的数据（十六进制）
 * @param  port   : 0 = UART0（485），1 = UART1（传感器）
 * @param  frame  : 帧数据
 * @param  length : 字节数
 */
static void debug_print_frame(uint8 port, const uint8 *frame, uint8 length)
{
    uint8 index;

    printf("RX uart%d len=%d:", (int)port, (int)length);
    for (index = 0u; index < length; index++) {
        putchar(' ');
        putchar(debug_hex_digits[(frame[index] >> 4) & 0x0Fu]);
        putchar(debug_hex_digits[frame[index] & 0x0Fu]);
    }
    putchar('\r');
    putchar('\n');
}
#endif

/**
 * @brief  上电初始化（顺序不能乱）
 */
static void system_bring_up(void)
{
    bsp_pin_init();          /* 第一步：485 方向脚输出低（默认收） */
    system_init();           /* 48 MHz 与 SDK 外设 */
    bsp_tick_init();         /* TMR0 1 ms */
    bsp_uart0_init();        /* P11/P02：485 9600，DE=P00 */
    bsp_uart1_init();        /* P13/P12：传感器 9600 */

    receiver_init(&uart0_receiver, RECEIVER_PORT_UART0, uart0_frame_buffer);
    receiver_init(&uart1_receiver, RECEIVER_PORT_UART1, uart1_frame_buffer);
    app_sensor_init();
    app_slave_init();
#if USER_DEBUG_LOG_ENABLE && (SENSOR_TEST_MODE != 0)
    app_sensor_test_init();
#endif

    IE_EA = 1;

#if USER_DEBUG_LOG_ENABLE
    USER_DEBUG_LOG("\r\nprobe start, fw %d.%d (debug on 485)\r\n",
                   (int)FIRMWARE_VERSION_MAJOR,
                   (int)FIRMWARE_VERSION_MINOR);
#endif
}

/**
 * @brief  处理 UART0（485/主板）收到的一帧：调试打印 + 从站应答
 */
static void handle_uart0_frame(void)
{
    uint8 frame_length;

    if (receiver_take_frame(&uart0_receiver, uart0_frame_buffer,
                            &frame_length) == 0u) {
        return;
    }

#if USER_DEBUG_LOG_ENABLE
    debug_print_frame(0u, uart0_frame_buffer, frame_length);
#endif
    app_slave_handle_frame(uart0_frame_buffer, frame_length);
}

/**
 * @brief  处理 UART1（传感器）收到的一帧：正常模式交给 app_sensor
 */
static void handle_uart1_frame(void)
{
    uint8 frame_length;

    if (receiver_take_frame(&uart1_receiver, uart1_frame_buffer,
                            &frame_length) == 0u) {
        return;
    }

#if USER_DEBUG_LOG_ENABLE
    debug_print_frame(1u, uart1_frame_buffer, frame_length);
#endif
#if USER_DEBUG_LOG_ENABLE && (SENSOR_TEST_MODE >= 1) && (SENSOR_TEST_MODE <= 3)
    app_sensor_test_handle_frame(uart1_frame_buffer, frame_length);
#elif USER_DEBUG_LOG_ENABLE && (SENSOR_TEST_MODE == 4)
    /* 模式 4：只做 485 从站，不处理传感器应答 */
#else
    app_sensor_handle_frame(uart1_frame_buffer, frame_length);
#endif
}

/**
 * @brief  主程序
 */
void main(void)
{
    system_bring_up();

    while (1) {
        WDT_KEY = WDT_KEY_VAL(0xAA);    /* 喂狗并清 wdt_pending */

        receiver_poll(&uart0_receiver);
        receiver_poll(&uart1_receiver);
#if USER_DEBUG_LOG_ENABLE && (SENSOR_TEST_MODE >= 1)
        app_sensor_test_task();
#else
        app_sensor_task();
#endif

        handle_uart0_frame();
        handle_uart1_frame();
    }
}




