// encoding UTF-8
/******************************************************************************
 * 模块：bsp_uart0
 * 职责：UART0 初始化/收发（9600 8N1；P11=TX、P02=RX，接 SP3485），带 485 方向
 * 时序：DE 拉高 -> 等 1 ms -> 逐字节发 -> 等最后字节完 -> 等 1 ms -> DE 拉低
 * 调试：USER_DEBUG_LOG_ENABLE=1 时 P00 常高（只发不收），printf 从 485 端看
 * 注意：bsp_uart0_send() 依赖 TMR0 节拍与 EA=1，只能在主循环调用
 ******************************************************************************/

#include "bsp_uart0.h"
#include "bsp_ring.h"
#include "bsp_pin.h"
#include "bsp_tick.h"

static uint8 xdata uart0_rx_buffer[BSP_UART_RX_BUFFER_SIZE];
static bsp_ring_t  uart0_rx_ring;

/**
 * @brief  UART0 接收中断：只把字节搬进环形缓冲
 */
void UART0_IRQHandler(void) interrupt UART0_IRQn
{
    uint8 received_byte;

    __IRQnIPnPush(UART0_IRQn);

    if (UART0_STA & UART_RX_DONE(0x1)) {
        received_byte = UART0_DATA;   /* 读 DATA 清 RX 完成标志 */
        BSP_RING_PUT_FROM_ISR(&uart0_rx_ring, received_byte);
    }

    __IRQnIPnPop(UART0_IRQn);
}

/**
 * @brief  UART0 初始化（9600 8N1，P11/P02，485 方向脚 P00）
 */
void bsp_uart0_init(void)
{
    uint16 divider;

    divider = (uint16)((SYSCLK - UART_BAUD_RATE) / UART_BAUD_RATE);

    /* P11：输出 + 复用为 UART0_TX（接 SP3485 DI） */
    P1_MD0 &= (uint8)~GPIO_P11_MODE_SEL(0x3);
    P1_MD0 |= GPIO_P11_MODE_SEL(0x1);
    FOUT_S11 = GPIO_FOUT_UART0_TX;

    /* P02：输入 + 复用为 UART0_RX（接 SP3485 RO） */
    P0_PU |= GPIO_P02_PULL_UP(0x01);      /* P02 上拉，防 485 RO 悬空 */
    P0_MD0 &= (uint8)~GPIO_P02_MODE_SEL(0x3);
    P0_MD0 |= GPIO_P02_MODE_SEL(0x0);
    FIN_S7 = GPIO_FIN_SEL_P02;

    UART0_BAUD1 = (uint8)((divider >> 8) & 0xFFu);
    UART0_BAUD0 = (uint8)(divider & 0xFFu);
    UART0_CON0 = UART_STOP_BIT(0x0) | UART_RX_IRQ_EN(0x1) | UART_EN(0x1);

    bsp_ring_init(&uart0_rx_ring, uart0_rx_buffer, BSP_UART_RX_BUFFER_SIZE);

#if USER_DEBUG_LOG_ENABLE
    /* 调试打印走 485：驱动器常开（RE# 同时为高，接收关），printf 才看得到 */
    bsp_pin_485_direction(BSP_485_DIR_TX);
#else
    bsp_pin_485_direction(BSP_485_DIR_RX);
#endif

    __EnableIRQ(UART0_IRQn);
}

/**
 * @brief  从接收环形缓冲取一个字节
 * @return 1 = 取到，0 = 空
 */
uint8 bsp_uart0_get_byte(uint8 *value)
{
    return bsp_ring_get(&uart0_rx_ring, value);
}

/**
 * @brief  向 485 总线发送一帧
 * @param  payload : 数据（CRC 由上层组好）
 * @param  length  : 字节数
 */
void bsp_uart0_send(const uint8 *payload, uint8 length)
{
    uint8 index;

    bsp_pin_485_direction(BSP_485_DIR_TX);
    bsp_tick_delay_ms(1u);       /* 驱动器稳定（1 字符 @9600 = 1.04 ms） */

    for (index = 0u; index < length; index++) {
        while (!(UART0_STA & UART_TX_DONE(0x1))) {
            /* 等上一字节发完 */
        }
        UART0_DATA = payload[index];
    }

    while (!(UART0_STA & UART_TX_DONE(0x1))) {
        /* 等最后字节发完 */
    }
    bsp_tick_delay_ms(1u);       /* 保住停止位后再释放总线 */
    bsp_pin_485_direction(BSP_485_DIR_RX);
}

#if USER_DEBUG_LOG_ENABLE
/**
 * @brief  直接写一个字节到 UART0（printf 用；调试模式下 P00 已常高）
 */
void bsp_uart0_send_byte_bypass(uint8 value)
{
    while (!(UART0_STA & UART_TX_DONE(0x1))) {
        /* 等发送空闲 */
    }
    UART0_DATA = value;
}
#endif
