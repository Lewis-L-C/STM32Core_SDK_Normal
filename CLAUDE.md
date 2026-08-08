# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 项目概述

STM32F103C8（STM32Core 核心板）+ 维特智能 JY901P 九轴 IMU 的陀螺仪偏航角测量工程。
核心算法是对 Z 轴陀螺仪角速度做**去零偏 + 时间积分**得到纯积分 Yaw（不受磁力计回拉），
通过 USART1 以 CSV 格式输出 `Roll, Pitch, GyroYaw`。

## 构建

- 工程文件：`MDK/Project.uvprojx`，用 Keil MDK5 打开，编译目标名为 `Project`。
- 命令行构建（Windows）：`"C:\Keil_v5\UV4\UV4.exe" -b MDK/Project.uvprojx -j0 -o build.log`
  （路径按本机 Keil 安装位置调整；`-b` 后台构建，`-o` 输出日志）。
- 清理编译产物：运行 `keilkilll.bat`（删除 *.o/*.axf/*.lst 等）。
- 固件输出：编译后生成 `MDK/Obj/Project.axf` 与 `MDK/Obj/Project.hex`。
- 下载/调试使用 ST-Link 或 J-Link（Keil 内 Download）。

## 架构

分层自定义布局（非 STM32CubeMX 标准布局）：

```
MDK/            Keil 工程目录（Project.uvprojx），Obj/List/DebugConfig 为编译产物，已 gitignore
Source/
  APP/Main.c              唯一应用入口：初始化、数据循环、串口命令处理
  Drive/                  板级驱动：UART1（调试）、UART2（传感器串口）、delay（SysTick）
  wit_c_sdk/              维特智能 WIT 协议 SDK（vendor 代码，协议解析 + 寄存器读写）
  STM32F10xLib/           STM32F1 标准外设库（StdPeriph）+ CMSIS + startup
```

### 数据流

`USART2 RX 中断` → `WitSerialDataIn()` 逐字节喂给 wit_c_sdk → `CopeWitData()` 解析到全局寄存器表 `sReg[]`
→ 回调 `SensorDataUpdata()` 置位 `s_cDataUpdate` → 主循环检测标志后读取 `sReg[Roll/Pitch/Yaw/GZ]` 计算。

### 关键全局状态（均在 Main.c）

- `sReg[]`：WIT 寄存器表（`extern` 自 wit_c_sdk），姿态数据源。
- `g_fGyroYaw`：纯积分偏航角；`g_fGyroBiasZ`：Z 轴零偏（开机前 200 帧自动校准）。
- `g_fYawScale`：比例系数，串口命令 `K<值>` 动态修改（范围 0.5~1.5）。
- 输出死区：`ANGLE_DEADZONE = 1.5°`。

### 串口命令（USART1 输入）

`Z`/`z` = Yaw 归零；`K<值>` = 设置比例系数；`h` = 帮助。

## 编码注意事项（重要）

- 源文件 `Main.c`、`keilkilll.bat` 为 **GBK（ANSI）编码**，注释含中文。
  用 UTF-8 直接改写会损坏中文注释/字符串。编辑后需转回 GBK 保存，或避免触碰中文字符。
- `README.md`、`.gitignore`、`CLAUDE.md` 为 UTF-8，保持 UTF-8。
- Windows 下批处理文件若含中文需 GBK 编码或在文件头加 `chcp 65001`。

## 已知事项

- 工程使用 `startup_stm32f10x_hd.s`（高密度启动文件），但 MCU 为 STM32F103C8（中等密度）。
  该组合当前可编译运行，改动启动/中断向量时需留意。
- 构建宏定义：`STM32F10X_MD, USE_STDPERIPH_DRIVER`（定义在 uvprojx 的 Define 中）。
- 芯片 Flash 64KB / RAM 20KB，注意 RAM 占用。

## Git 工作流

- 修改代码后双击 `update_git.bat`：自动 `git add .` → `git commit`（自动生成提交说明）→ `git push`。
- 首次推送后远端为 GitHub（Public 仓库，账号 Lewis-L-C）。
