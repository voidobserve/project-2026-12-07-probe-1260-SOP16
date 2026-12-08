// encoding UTF-8
/******************************************************************************
 * 模块：user_config
 * 职责：本工程全部编译期开关与常量（改参数只改这里）
 * 注意：不定义变量；临界区宏的实现见 component/bsp/bsp_irq.c
 ******************************************************************************/

#ifndef __USER_CONFIG_H__
#define __USER_CONFIG_H__

/* ---------------------------------------------------------------- 调试打印 */
/* 1 = printf 从 UART0（P11，经 SP3485）输出，485 端可看；P00 常高、只发不收
 * 0 = 关闭打印，恢复 485 Modbus 从站（**正式交付件用 0**） */
#define USER_DEBUG_LOG_ENABLE      0

/* 传感器功能测试模式（始终定义，0 = 关闭；只有 USER_DEBUG_LOG_ENABLE=1 时才编译测试逻辑）：
 *   1 = 一直读传感器硬件/固件版本号（0x0020/0x0021），验证 TTL 段通信
 *   2 = 唤醒测试：上电唤醒一次，之后不再唤醒地轮询（实测：低功耗传感器会睡，need=1）
 *   3 = 一直读数据并打印（液位/温度/电导率），验证测量链路
 *   4 = 上位机联调：不轮询传感器，把固定测试值放进缓存，由 485 从站返回
 *   5 = UART1 回环自测：把 P13/P12 短接，自发自收，验证 MCU 串口链路
 * 注意：1~3 会往 485 打印，别同时接上位机；4 只在启动时打印一次，之后保持总线干净
 */
#define SENSOR_TEST_MODE           0

#if USER_DEBUG_LOG_ENABLE
#define USER_DEBUG_LOG             printf 
#else
#define USER_DEBUG_LOG 
#endif

/* ---------------------------------------------------------------- 临界区 */
/* 8051 只有全局中断开关 EA：进入时保存 EA 并关中断，退出时恢复，允许嵌套 */
void sys_irq_enter_critical(void);
void sys_irq_exit_critical(void);

#define SYS_ENTER_CRITICAL_SECTION()   sys_irq_enter_critical()
#define SYS_EXIT_CRITICAL_SECTION()    sys_irq_exit_critical()

/* ---------------------------------------------------------------- 串口参数 */
/* 两路固定 9600 8N1：分频 = (48000000 - 9600) / 9600 = 4999，误差 0% */
#define UART_BAUD_RATE             9600u

/* 每路接收环形缓冲（必须是 2 的幂，掩码取模；Modbus 本工程帧 <= 40B） */
#define BSP_UART_RX_BUFFER_SIZE    128u

/* ------------------------------------------------------------ Modbus 参数 */
#define SENSOR_MODBUS_ADDR         0x01u   /* 传感器从站地址（出厂默认） */
#define PROBE_MODBUS_ADDR          0x02u   /* 探头对主板的从站地址 */

#define RECEIVER_FRAME_MAX         64u     /* 单帧最大字节数（<= 缓冲大小） */
#define RECEIVER_FRAME_MIN         4u      /* 地址 + 功能码 + CRC 两字节 */
#define TRANSMITTER_FRAME_MAX      32u

/* 3.5 字符 @9600(8N1) = 3.646 ms，取 4 ms（TMR0 1 ms 节拍计 4 次） */
#define FRAME_IDLE_MS              4u

/* ------------------------------------------------------------ 传感器轮询 */
/* 周期 1 s；每次先发 0x8F 唤醒、等 200 ms 再读（传感器手册要求 >=200 ms） */
#define SENSOR_POLL_PERIOD_MS      1000u
#define SENSOR_WAKE_ENABLE         1u      /* 1=每次采集前发 0x8F（实测低功耗，必须每次唤醒） */
#define SENSOR_WAKE_WAIT_MS        200u
#define SENSOR_RESP_TIMEOUT_MS     500u   /* 手册要求 500 ms；实测应答约 205~240 ms（ECLT 3.2） */
#define SENSOR_RETRY_MAX           2u     /* 失败重试次数；每次重试都重新唤醒（低功耗） */

/* ---------------------------------------------------------------- 版本 */
#define FIRMWARE_VERSION_MAJOR     0u // 主版本号
#define FIRMWARE_VERSION_MINOR     1u // 次版本号

#endif /* __USER_CONFIG_H__ */





































