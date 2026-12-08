// encoding UTF-8
/******************************************************************************
 * 模块：transmitter
 * 职责：组 Modbus 应答帧并发送（CRC 校验字段由本模块追加）
 * 注意：一帧最大 TRANSMITTER_FRAME_MAX 字节；寄存器数量上限按缓冲反算
 ******************************************************************************/

#include "transmitter.h"
#include "../bsp/bsp_uart0.h"
#include "../common/crc16.h"
#include "../../user_config.h"

/* 0x03 应答帧：地址1 + 功能码1 + 字节数1 + 数据(2N) + CRC2 */
#define TRANSMITTER_READ_OVERHEAD    5u
#define TRANSMITTER_MAX_REGISTERS \
    ((uint8)((TRANSMITTER_FRAME_MAX - TRANSMITTER_READ_OVERHEAD) / 2u))

static uint8 xdata transmitter_frame[TRANSMITTER_FRAME_MAX];

/**
 * @brief  追加 CRC 并发送
 * @param  length : 不含 CRC 的长度
 * @return 发出去的整帧长度（0 = 出错）
 */
static uint8 transmitter_append_and_send(uint8 length)
{
    uint16 crc_value;

    if (length > (TRANSMITTER_FRAME_MAX - 2u)) {
        return 0u;
    }

    crc_value = crc16_modbus(transmitter_frame, length);
    transmitter_frame[length] = (uint8)(crc_value & 0xFFu);        /* 低字节先发 */
    length++;
    transmitter_frame[length] = (uint8)((crc_value >> 8) & 0xFFu);
    length++;

    bsp_uart0_send(transmitter_frame, length);
    return length;
}

/**
 * @brief  0x03 读保持寄存器应答
 * @param  slave          : 从站地址
 * @param  registers      : 寄存器值数组（主机字节序）
 * @param  register_count : 寄存器个数
 * @return 整帧长度（0 = 参数越界）
 */
uint8 transmitter_reply_read(uint8 slave, const uint16 *registers,
                             uint8 register_count)
{
    uint8 index;

    if (register_count > TRANSMITTER_MAX_REGISTERS) {
        return 0u;
    }

    transmitter_frame[0] = slave;
    transmitter_frame[1] = 0x03u;
    transmitter_frame[2] = (uint8)(register_count * 2u);

    for (index = 0u; index < register_count; index++) {
        transmitter_frame[3u + (index * 2u)] =
            (uint8)((registers[index] >> 8) & 0xFFu);   /* 高字节在前 */
        transmitter_frame[4u + (index * 2u)] =
            (uint8)(registers[index] & 0xFFu);
    }

    return transmitter_append_and_send((uint8)(3u + (register_count * 2u)));
}

/**
 * @brief  0x06 写单寄存器应答（原样回显）
 * @return 整帧长度（固定 8）
 */
uint8 transmitter_reply_write(uint8 slave, uint16 address, uint16 value)
{
    transmitter_frame[0] = slave;
    transmitter_frame[1] = 0x06u;
    transmitter_frame[2] = (uint8)((address >> 8) & 0xFFu);
    transmitter_frame[3] = (uint8)(address & 0xFFu);
    transmitter_frame[4] = (uint8)((value >> 8) & 0xFFu);
    transmitter_frame[5] = (uint8)(value & 0xFFu);

    return transmitter_append_and_send(6u);
}

/**
 * @brief  异常应答（功能码最高位置 1）
 * @param  exception_code : 0x01 非法功能 / 0x02 非法地址 / 0x03 非法数据 / 0x04 从站故障
 * @return 整帧长度（固定 5）
 */
uint8 transmitter_reply_exception(uint8 slave, uint8 function,
                                  uint8 exception_code)
{
    transmitter_frame[0] = slave;
    transmitter_frame[1] = (uint8)(function | 0x80u);
    transmitter_frame[2] = exception_code;

    return transmitter_append_and_send(3u);
}
