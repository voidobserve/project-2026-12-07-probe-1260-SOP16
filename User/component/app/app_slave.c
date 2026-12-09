// encoding UTF-8
/******************************************************************************
 * 模块：app_slave
 * 职责：Modbus 从站请求处理（0x03 读 / 0x06 写命令）与寄存器表
 * 注意：只支持 0x03、0x06；其它功能码回异常 0x01
 *       帧长度不对/地址不匹配：静默丢弃（Malformed 帧不应答）
 *       写命令先校验再记录，非法值不改变命令寄存器
 ******************************************************************************/

#include "app_slave.h"
#include "app_sensor.h"
#include "../transmitter/transmitter.h"
#include "../../user_config.h"

#define SLAVE_MAX_READ_REGISTERS  8u
#define SLAVE_FRAME_LENGTH        8u      /* 地址+功能码+4 数据+CRC2 */

static uint16 slave_last_command;

/**
 * @brief  读身份/状态类寄存器（0x0000~0x0003）
 * @return 1 = 地址支持
 */
static uint8 app_slave_read_status_register(uint16 address, uint16 *value)
{
    uint16 status_value;

    if (address == SLAVE_REG_DEVICE_ID) {
        *value = 0x0000u;          /* 保留，不暴露芯片型号 */
        return 1u;
    }
    if (address == SLAVE_REG_VERSION) {
        *value = (uint16)(((uint16)FIRMWARE_VERSION_MAJOR << 8) |
                          (uint16)FIRMWARE_VERSION_MINOR);
        return 1u;
    }
    if (address == SLAVE_REG_STATUS) {
        status_value = 0u;
        if (app_sensor_is_data_valid() != 0u) {
            status_value |= SLAVE_STATUS_DATA_VALID;
        }
        if (app_sensor_fault_code() != 0u) {
            status_value |= SLAVE_STATUS_SENSOR_FAULT;
        }
#if USER_DEBUG_LOG_ENABLE
        status_value |= SLAVE_STATUS_DEBUG_MODE;
#endif
        *value = status_value;
        return 1u;
    }
    if (address == SLAVE_REG_FAULT) {
        *value = (uint16)app_sensor_fault_code();
        return 1u;
    }

    return 0u;
}

/**
 * @brief  读测量/命令/镜像类寄存器（0x0004 起）
 * @return 1 = 地址支持
 */
static uint8 app_slave_read_measure_register(uint16 address, uint16 *value)
{
    uint8 sensor_index;

    if (address == SLAVE_REG_TEMPERATURE) {
        *value = (uint16)app_sensor_temperature_x10();
        return 1u;
    }
    if (address == SLAVE_REG_CONDUCTIVITY) {
        *value = app_sensor_conductivity_x10();
        return 1u;
    }
    if (address == SLAVE_REG_TDS) {
        *value = app_sensor_tds_x10();
        return 1u;
    }
    if (address == SLAVE_REG_LEVEL) {
        *value = (uint16)app_sensor_level();
        return 1u;
    }
    if (address == SLAVE_REG_SAMPLE_COUNT) {
        *value = app_sensor_sample_count();
        return 1u;
    }
    if (address == SLAVE_REG_POLL_PERIOD) {
        *value = (uint16)(SENSOR_POLL_PERIOD_MS / 1000u);
        return 1u;
    }
    if (address == SLAVE_REG_SENSOR_ADDR) {
        *value = (uint16)SENSOR_MODBUS_ADDR;
        return 1u;
    }
    if (address == SLAVE_REG_COMMAND) {
        *value = slave_last_command;
        return 1u;
    }
    if ((address >= SLAVE_REG_MIRROR_BASE) &&
        (address <= SLAVE_REG_MIRROR_END)) {
        sensor_index = (uint8)(address - SLAVE_REG_MIRROR_BASE);
        *value = app_sensor_sensor_register(sensor_index);
        return 1u;
    }

    return 0u;
}

/**
 * @brief  读一个寄存器（0 = 地址不支持）
 */
static uint8 app_slave_read_register(uint16 address, uint16 *value)
{
    if (address <= SLAVE_REG_FAULT) {
        return app_slave_read_status_register(address, value);
    }
    return app_slave_read_measure_register(address, value);
}

/**
 * @brief  执行写命令寄存器（先校验，通过后记录；非法值不改命令）
 * @return 1 = 已接受；0 = 非法值
 */
static uint8 app_slave_execute_command(uint16 command)
{
    if ((command != SLAVE_COMMAND_SAMPLE) &&
        (command != SLAVE_COMMAND_CLEAR) &&
        (command != SLAVE_COMMAND_NONE)) {
        return 0u;
    }

    slave_last_command = command;

    if (command == SLAVE_COMMAND_SAMPLE) {
        app_sensor_request_sample();
    } else if (command == SLAVE_COMMAND_CLEAR) {
        app_sensor_clear_fault();
    }

    return 1u;
}

/**
 * @brief  处理 0x03 读保持寄存器（长度不对静默丢弃）
 */
static void app_slave_handle_read(const uint8 *frame, uint8 length)
{
    uint16 start_address;
    uint16 register_count;
    uint16 register_value;
    uint16 values[SLAVE_MAX_READ_REGISTERS];
    uint8  index;

    if (length != SLAVE_FRAME_LENGTH) {
        return;
    }

    start_address  = (uint16)frame[2];
    start_address  = (uint16)(start_address << 8);
    start_address |= (uint16)frame[3];

    register_count  = (uint16)frame[4];
    register_count  = (uint16)(register_count << 8);
    register_count |= (uint16)frame[5];

    if ((register_count == 0u) ||
        (register_count > SLAVE_MAX_READ_REGISTERS)) {
        transmitter_reply_exception(PROBE_MODBUS_ADDR, 0x03u, 0x03u);
        return;
    }

    for (index = 0u; index < register_count; index++) {
        register_value = 0u;
        if (app_slave_read_register((uint16)(start_address + index),
                                    &register_value) == 0u) {
            transmitter_reply_exception(PROBE_MODBUS_ADDR, 0x03u, 0x02u);
            return;
        }
        values[index] = register_value;
    }

    (void)transmitter_reply_read(PROBE_MODBUS_ADDR, values,
                                 (uint8)register_count);
}

/**
 * @brief  处理 0x06 写单寄存器（长度不对静默丢弃）
 */
static void app_slave_handle_write(const uint8 *frame, uint8 length)
{
    uint16 register_address;
    uint16 register_value;

    if (length != SLAVE_FRAME_LENGTH) {
        return;
    }

    register_address  = (uint16)frame[2];
    register_address  = (uint16)(register_address << 8);
    register_address |= (uint16)frame[3];

    register_value  = (uint16)frame[4];
    register_value  = (uint16)(register_value << 8);
    register_value |= (uint16)frame[5];

    if (register_address != SLAVE_REG_COMMAND) {
        transmitter_reply_exception(PROBE_MODBUS_ADDR, 0x06u, 0x02u);
        return;
    }

    if (app_slave_execute_command(register_value) == 0u) {
        transmitter_reply_exception(PROBE_MODBUS_ADDR, 0x06u, 0x03u);
        return;
    }

    (void)transmitter_reply_write(PROBE_MODBUS_ADDR, register_address,
                                  register_value);
}

/**
 * @brief  初始化从站模块
 */
void app_slave_init(void)
{
    slave_last_command = SLAVE_COMMAND_NONE;
}

/**
 * @brief  处理一帧来自主板的请求
 * @param  frame  : 整帧（含 CRC，receiver 已校验）
 * @param  length : 字节数
 */
void app_slave_handle_frame(const uint8 *frame, uint8 length)
{
    if (length < RECEIVER_FRAME_MIN) {
        return;
    }
    if (frame[0] != PROBE_MODBUS_ADDR) {
        return;                     /* 不是本机地址；桥接模式以后再加 */
    }

    switch (frame[1]) {
    case 0x03u:
        app_slave_handle_read(frame, length);
        break;

    case 0x06u:
        app_slave_handle_write(frame, length);
        break;

    default:
        transmitter_reply_exception(PROBE_MODBUS_ADDR, frame[1], 0x01u);
        break;
    }
}
