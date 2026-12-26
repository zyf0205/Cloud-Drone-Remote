# Cloud-Drone-Remote 遥控器

基于 STM32F103C8T6 + FreeRTOS V9.0.0 的四轴遥控器端（发送端）。4 路摇杆经 ADC + DMA 后台采集，按 100 Hz 组帧，通过 NRF24L01+ 单向发送给飞控。

配套飞控：[Cloud-Drone](../Cloud-Drone)

## 目录结构

```text
Cloud-Drone-Remote/
├── remote.uvprojx             Keil MDK 工程
├── docs/                      原理图 PDF
├── build/                     编译产物（不入库）
└── src/
    ├── main.c                  程序入口
    ├── app/                    任务、RTOS 装配、系统初始化
    ├── control/                遥控通道状态与 32 字节协议
    ├── bsp/                    NRF24L01+、EEPROM、按键、蜂鸣器驱动
    ├── driver/                 ADC+DMA、I2C、SPI、TIM、延时驱动
    ├── include/                公共数据结构与故障标志
    ├── FreeRTOS/               FreeRTOS V9.0.0 内核与移植层
    ├── Lib/                    STM32F10x 标准外设库
    └── StartUp/                启动文件与异常向量
```

## 硬件概要

| 项目 | 配置 |
|---|---|
| 主控 | STM32F103C8T6，无外部晶振，HSI 8 MHz ÷ 2 × 12 = 48 MHz |
| 摇杆 ADC | ADC1 扫描 PA0=Yaw、PA1=THR、PA2=Pitch、PA3=Roll，DMA1 通道 1 循环搬运 |
| 软件 I2C | PB6=SCL，PB7=SDA，挂载 AT24C02 EEPROM（0xA0） |
| 软件 SPI | PB13=SCK，PB14=MISO，PB15=MOSI，接 NRF24L01+（PB12=CSN，PA11=CE，PA8=IRQ） |
| 蜂鸣器 | PA12 推挽输出，高电平发声 |
| 按键 | AUX1=PA15，AUX2=PB11，AUX3=PC14，AUX4=PC15；微调 左/右=PA6/PA7，前/后=PB0/PB1 |
| 毫秒时钟 | TIM3：48 MHz 输入，PSC=47、ARR=999 → 1 kHz；SysTick 留给 FreeRTOS |

更多引脚与参数见 `docs/遥控原理图.pdf`。

## 运行架构

```text
ADC1 + DMA1 通道 1 → 4 路摇杆后台循环刷新

Task_RC_Tx（10 ms，Prio 4）
  读 ADC 快照 → 映射/微调/低通/钳位 → 组 32 B 帧 → NRF24L01+ 发送
  上报心跳位

Task_Input（20 ms，Prio 3）
  扫描 8 路按键 → 翻转 AUX / 调整微调 → 投递存储队列与提示音
  上报心跳位

Task_Monitor（500 ms，Prio 2）→ 心跳齐全才喂 IWDG，记录栈高水位
Task_Storage（Prio 2）→ 阻塞等待微调快照，异步写 AT24C02 并回读校验
Task_Buzzer（Prio 1）→ 阻塞等待事件，输出按键音与故障报警
Idle（Prio 0）→ 进入 __WFI() 睡眠
```

| 任务 | 优先级 | 栈（字） | 触发 | 独占资源 |
|---|---|---|---|---|
| `Task_RC_Tx` | 4 | 160 | 10 ms 周期 | NRF24L01+ |
| `Task_Input` | 3 | 128 | 20 ms 周期 | 8 路按键 GPIO |
| `Task_Storage` | 2 | 128 | 队列阻塞 | 软件 I2C / AT24C02 |
| `Task_Monitor` | 2 | 128 | 500 ms 周期 | IWDG |
| `Task_Buzzer` | 1 | 128 | 队列阻塞 | 蜂鸣器 PA12 |

单一硬件所有权，任务间只通过任务通知（心跳位）、覆盖队列（微调快照，长度 1）和事件队列（提示音，长度 8）通信。

## 按键

按键每 20 ms 扫描一次，去抖后单次触发，松手后解锁下一次。

| 按键 | 引脚 | 功能 | 蜂鸣器 |
|---|---|---|---|
| AUX1 | PA15 | 飞行模式循环：手动 → 定高 → 定点 | 单短鸣 |
| AUX2 | PB11 | 预留 | 单短鸣 |
| AUX3 | PC14 | 触发飞控 MPU 校准 | 单短鸣 |
| AUX4 | PC15 | 预留 | 单短鸣 |
| 左 / 右 | PA6 / PA7 | Roll 微调 −5 / +5 | 单短鸣 / 到限位双短促 |
| 前 / 后 | PB0 / PB1 | Pitch 微调 −5 / +5 | 单短鸣 / 到限位双短促 |

微调范围 ±250，步进 5，写入 AT24C02 掉电保存；上电读回时校验范围与步进，非法值归零。

通道映射：`1000 + scale × ADC + 微调`，Roll/Pitch/Yaw 的 scale 为 0.25，油门为 0.20；结果经一阶低通（新值权重 0.25）后钳位到 `[1000, 2000]`。

## 蜂鸣器

| 场景 | 声型 |
|---|---|
| 上电 | 短鸣 200 ms |
| 按键确认 | 短鸣 40 ms |
| 微调到限位 | 双短促 30 + 40 + 30 ms |
| NRF 故障（停止发送） | 每秒长鸣 400 ms / 停 600 ms |
| EEPROM 故障（仍可发送） | 每秒两短鸣 100 / 100 / 100 / 700 ms |
| 栈溢出 / 堆耗尽 | 立即关中断长鸣 |

上电读微调失败时两轴归零；运行中写失败则停止写入并保留当前内存值。

## 无线帧

| 偏移 | 内容 |
|---|---|
| 0 / 1 | `0xAA` / `0xAF` |
| 2 / 3 | `0x03` / `0x1B` |
| 4~19 | 8 通道大端 `uint16_t`：roll、pitch、thr、yaw、AUX1~4，量程 1000~2000 |
| 20~30 | 保留，全 `0x00` |
| 31 | 前 31 字节累加和的低 8 位 |

射频参数：RF_CH=1，地址 `{0xE1, 0xE2, 0xE3, 0xE4, 0xE5}`，32 字节定长载荷，1 Mbps / 0 dBm，关闭自动应答，CRC16。飞控端接收参数必须与此完全一致。

## 编译

Keil MDK-ARM AC5（C99 模式），工程文件 `remote.uvprojx`。

```bash
UV4.exe -j0 -b "remote.uvprojx" -o "build\logs\build.log"
```

- `-b` 增量编译，`-r` 全量重编，`-j0` 不弹 IDE 窗口
- 成功标志：日志末尾 `0 Error(s), 0 Warning(s)`
- 产物：`build/keil/remote.hex`

## 调试观测

在 Keil / J-Link Watch 窗口观察：

| 变量 | 说明 |
|---|---|
| `g_boot_fault` | bit0 = NRF 故障，bit1 = EEPROM 故障 |
| `g_stack_hwm` | 5 个任务的剩余栈高水位（字），越接近 0 越危险 |
| `Remote` | 当前 8 通道实时值 |
| `g_tx_ok` / `g_tx_errors` / `g_tx_recoveries` | 发射成功、失败及重新配置次数 |
