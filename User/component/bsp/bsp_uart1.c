// encoding UTF-8
/******************************************************************************
 * 模块：bsp_uart1
 * 职责：UART1 初始化/收发（9600 8N1；P12=TX、P13=RX，接传感器 TTL）
 * 实测：2026-12-08 按实物对调（传感器 TX→P13、RX→P12），原 P13=TX/P12=RX 收发不通
 * 注意：没有 485 方向控制；传感器与调试打印已分到不同串口，互不干扰
 ******************************************************************************/

#include "bsp_uart1.h"
#include "bsp_ring.h"
#include "../../user_config.h"

static uint8 xdata uart1_rx_buffer[BSP_UART_RX_BUFFER_SIZE];
static bsp_ring_t uart1_rx_ring;

/**
 * @brief  UART1 接收中断：只把字节搬进环形缓冲
 */
void UART1_IRQHandler(void) interrupt UART1_IRQn
{
    uint8 received_byte;

    __IRQnIPnPush(UART1_IRQn);

    if (UART1_STA & UART_RX_DONE(0x1)) {
        received_byte = UART1_DATA; /* 读 DATA 清 RX 完成标志 */
        BSP_RING_PUT_FROM_ISR(&uart1_rx_ring, received_byte);
    }

    __IRQnIPnPop(UART1_IRQn);
}

/**
 * @brief  UART1 初始化（9600 8N1，P13/P12，接传感器）
 */
void bsp_uart1_init(void)
{
    uint16 divider;

    divider = (uint16)((SYSCLK - UART_BAUD_RATE) / UART_BAUD_RATE);

    /* P12：输出 + 复用为 UART1_TX（接传感器 RX） */
    P1_MD0 &= (uint8)~GPIO_P12_MODE_SEL(0x3);
    P1_MD0 |= GPIO_P12_MODE_SEL(0x1);
    FOUT_S12 = GPIO_FOUT_UART1_TX;

    /* P13：输入 + 复用为 UART1_RX（接传感器 TX） */
    P1_MD0 &= (uint8)~GPIO_P13_MODE_SEL(0x3);
    P1_MD0 |= GPIO_P13_MODE_SEL(0x0);
    FIN_S8 = GPIO_FIN_SEL_P13;

    UART1_BAUD1 = (uint8)((divider >> 8) & 0xFFu);
    UART1_BAUD0 = (uint8)(divider & 0xFFu);
    UART1_CON0 = UART_STOP_BIT(0x0) | UART_RX_IRQ_EN(0x1) | UART_EN(0x1);

    bsp_ring_init(&uart1_rx_ring, uart1_rx_buffer, BSP_UART_RX_BUFFER_SIZE);

    __EnableIRQ(UART1_IRQn);
}

/**
 * @brief  从接收环形缓冲取一个字节
 * @return 1 = 取到，0 = 空
 */
uint8 bsp_uart1_get_byte(uint8 *value)
{
    return bsp_ring_get(&uart1_rx_ring, value);
}

/**
 * @brief  向传感器发送一帧
 * @param  payload : 数据（CRC 由上层组好）
 * @param  length  : 字节数
 */
void bsp_uart1_send(const uint8 *payload, uint8 length)
{
    uint8 index;

    for (index = 0u; index < length; index++) {
        while (!(UART1_STA & UART_TX_DONE(0x1))) {
            /* 等上一字节发完 */
        }
        UART1_DATA = payload[index];
    }
}
