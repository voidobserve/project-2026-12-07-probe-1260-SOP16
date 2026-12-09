# 深井电导率探头（TX8C1260 SOP16）

探头板固件：周期读取 UART TTL 传感器（Modbus RTU 主站），以 Modbus RTU 从站
（地址 0x02）经 485 应答主板。电源由主板控制，本工程不做低功耗、不检测电源、不保存参数。

## 快速开始

| 事项 | 命令 / 位置 |
| --- | --- |
| 构建 | `pwsh -File .agents/tools/build.ps1`（0 error / 0 warning） |
| 产物 | `.agents/build/Demo.hex`、`.agents/build/listings/Demo_ci.m51` |
| 文档 | `docs/`（先读 `docs/README.md`） |
| 烧录 | 由人用 μVision/TXLink 完成，AI 不烧录 |

## 关键事实

- 芯片：TX8C1260SO16，48 MHz，Keil C51；`code=4950 xdata=597 data=9.0`（2026-12-09 正式版）。
- 串口：UART1（P12=TX、P13=RX）传感器 9600 8N1；UART0（P11/P02）485 9600 8N1，DE=P00。
- 调试：`USER_DEBUG_LOG_ENABLE=0` 为正式版；改 1 后 printf 走 UART0（485 端看），传感器在 UART1 照常轮询。

## 调试与测试模式

改 `user_config.h`：`USER_DEBUG_LOG_ENABLE=1` 打开打印，再把 `SENSOR_TEST_MODE` 设为 1~5：

| 值 | 用途 |
| --- | --- |
| 1 | 每次唤醒后读传感器硬件/固件版本号（0x0020/0x0021），验证 TTL 段 |
| 2 | 唤醒测试：上电唤醒一次，之后不唤醒地读 |
| 3 | 每次唤醒后读液位/温度/电导率/TDS 并打印（量产策略验证） |
| 4 | 上位机联调：不接传感器，从站返回固定测试值（不打印） |
| 5 | UART1 回环自测：把 P13/P12 短接，自发自收验证 MCU 串口链路 |

打印格式：`DATA level=1 temp=253 cond=1234 tds=100 ok=1`、`VER hw=42 fw=1 ok=1`、`WAKE ok=1 ms=237 need=1`。

2026-12-09 实测：模式 2 出现 `need=1`，**确认传感器是低功耗版本**（会休眠），正式版每次采集前发 `0x8F` 唤醒；采集为**固定 1 s 节拍**（本轮开始 +1000 ms）。

## 目录

```
User/            业务代码（main.c、user_config.h、component/{bsp,common,receiver,transmitter,app}）
Libraries/       原厂 SDK（不要改链接脚本/启动文件/时钟配置）
Project/Keil/    Keil 工程（Project.uvproj）
docs/            工程文档（README + 01/02/03/05）
.agents/         本地配置与构建脚本（不入库）
```

详细设计见 `.agents/方案-探头通信与软件框架-讨论稿.md`。
