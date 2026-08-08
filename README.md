# STM32Core JY901P 陀螺仪偏航角工程

## 项目简介

基于 **STM32F103C8**（STM32Core 核心板）的陀螺仪偏航角测量工程。

- **MCU**：STM32F103C8（Cortex-M3，64KB Flash / 20KB RAM）
- **传感器**：WIT 维特智能 **JY901P**（九轴 IMU，通过 USART2 串口连接）
- **工程功能**：读取 JY901P 的姿态数据，对 Z 轴陀螺仪做**去零偏 + 时间积分**，得到**不受磁力计回拉的纯陀螺仪偏航角（Gyro Yaw）**，并实时通过 USART1 串口输出 `Roll, Pitch, GyroYaw`，可用于无磁环境下的航向测量。

### 硬件接线

```
USB-TTL               STM32Core                 JY901P
VCC   -------->       VCC  (5V/3.3V)
TX    -------->       RX1  (PA10)
RX    -------->       TX1  (PA9)
GND   -------->       GND
                      RX2  (PA3)   -----------  TX
                      TX2  (PA2)   -----------  RX
                      PA1  (485 方向控制脚，接传感器 485-RE/DE)
```

## 开发环境

- **Keil MDK5**（uVision5，工程文件 `MDK/Project.uvprojx`）
- **ARM Compiler V5**（ARMCC V5.06 update 5，`uAC6=0`）
- **STM32 标准外设库（StdPeriph）** —— 非 HAL/LL 库
- **STM32F1xx DFP** 器件包：`Keil.STM32F1xx_DFP.2.4.1`
- **维特智能 wit_c_sdk**（WIT 传感器协议解析 SDK）

## 工程结构

```
STM32Core_SDK_Normal/
├── MDK/                        # Keil 工程目录
│   ├── Project.uvprojx         # Keil 工程文件（双击打开）
│   ├── Obj/                    # 编译输出（已被 .gitignore 忽略）
│   ├── List/                   # 编译列表文件（忽略）
│   ├── DebugConfig/            # 调试配置缓存（忽略）
│   └── RTE/                    # Run-Time Environment 配置
├── Source/
│   ├── APP/                    # 用户应用层
│   │   └── Main.c              # 主程序：数据采集、积分、串口命令处理
│   ├── Drive/                  # 板级驱动层
│   │   ├── UART1.c/.h          # USART1 调试串口（printf 输出）
│   │   ├── UART2.c/.h          # USART2 传感器串口（含 485 方向控制 + 接收中断）
│   │   ├── delay.c/.h          # SysTick 延时（毫秒/微秒）
│   │   ├── DIO.c/.h            # 通用数字 IO 驱动
│   │   ├── IOI2C.c/.h          # 软件 I2C 驱动
│   │   └── REG.h               # 寄存器定义
│   ├── wit_c_sdk/              # 维特智能传感器 SDK
│   │   ├── wit_c_sdk.c/.h      # WIT 协议解析/寄存器读写
│   │   └── REG.h               # 传感器寄存器地址定义
│   └── STM32F10xLib/           # STM32F1 标准外设库
│       ├── inc/                # 外设头文件
│       ├── src/                # 外设源文件
│       ├── M3/                 # CMSIS 核心（core_cm3、stm32f10x.h）
│       └── startup/            # 启动文件（startup_stm32f10x_hd.s）
└── keilkilll.bat               # 清理编译中间文件脚本
```

## 功能模块

| 模块 | 说明 |
|------|------|
| **USART1** | 调试/数据输出串口，波特率 921600，通过 `printf` 输出 |
| **USART2** | 传感器通信串口，波特率 921600（启动时自动扫描），接收中断喂给 WIT SDK |
| **GPIO** | PA1 用于 485 收发方向控制 |
| **SysTick** | 系统时基，用于延时与积分时间戳 |
| **陀螺仪积分** | Z 轴角速度去零偏后按时间积分得到 Yaw，并限定在 ±180° |
| **自动校准** | 上电采集前 200 帧做 Z 轴零偏校准 |
| **死区滤波** | 角度变化小于 1.5° 不输出，抑制噪声抖动 |
| **串口命令** | `Z`（Yaw 归零）、`K<值>`（设置比例系数 0.5~1.5）、`h`（帮助） |

## 使用方法

### 1. 打开工程

双击 `MDK/Project.uvprojx`，用 Keil MDK5 打开。

### 2. 编译

Keil 中点击 **Build**（或快捷键 `F7`），编译通过后会自动生成：

- `MDK/Obj/Project.axf`
- `MDK/Obj/Project.hex`

### 3. 下载

通过 ST-Link / J-Link 连接 STM32Core 板，点击 **Download**（`F8`）烧录到芯片。

### 4. 运行验证

用 USB-TTL 接 PA9（TX1）/ PA10（RX1），打开串口调试助手，波特率 **921600**：

- 上电后自动扫描 JY901P 波特率并完成陀螺仪校准
- 持续输出 `Roll, Pitch, GyroYaw` 三轴角度
- 输入 `Z` 回车 → Yaw 归零；`K0.947` 回车 → 设置比例系数

> ⚠️ 校准期间请保持模块静止；输出数据为 CSV 格式（`Roll,Pitch,GyroYaw`），可直接导入上位机绘制曲线。
