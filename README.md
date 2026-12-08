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

- 芯片：TX8C1260SO16，48 MHz，Keil C51；`code=4913 xdata=594 data=9.0`（2026-12-07 正式版）。
- 串口：UART0（P13/P12）传感器 9600 8N1；UART1（P11/P02）485 9600 8N1，DE=P00。
- 调试：`USER_DEBUG_LOG_ENABLE=0` 为正式版；改 1 后 printf 走 UART0 且暂停传感器轮询。

## 目录

```
User/            业务代码（main.c、user_config.h、component/{bsp,common,receiver,transmitter,app}）
Libraries/       原厂 SDK（不要改链接脚本/启动文件/时钟配置）
Project/Keil/    Keil 工程（Project.uvproj）
docs/            工程文档（README + 01/02/03/05）
.agents/         本地配置与构建脚本（不入库）
```

详细设计见 `.agents/方案-探头通信与软件框架-讨论稿.md`。
