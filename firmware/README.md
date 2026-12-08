# ATK_FOC STM32F407IGT6

在 ATK-DMF407 V1.2 核心板上复位后立即通过 USART1 发送 `ATK_FOC`，此后约每秒发送一行。工程采用 GNU Arm GCC、CMake 和 Ninja，启动地址为内部 Flash 的 `0x08000000`。默认使用复位后的 HSI 16 MHz，时钟配置和串口输出均独立于外部晶振。

## 编译

应用入口是 [main.c](main.c)。GPIO、RCC 和 USART 配置使用标准外设库函数，1 ms 节拍使用 CMSIS 的 `SysTick_Config`。CMake 编译 STM32F407IGT6 支持的驱动，应用包含 `stm32f4xx.h` 即可调用 ADC、TIM、DMA 等接口，链接器会移除未使用的函数。

工程从 STSW-STM32065 V1.8.0 中选取 F407 和 GCC 使用的文件。[ST 产品页](https://www.st.com/en/embedded-software/stsw-stm32065.html) · [来源版本](https://github.com/whimsicalraps/STM32F4xx_DSP_StdPeriph_Lib/tree/413abc8af439fc11d21d22dfe7d77f8cb80ac177)

- [STM32F4xx_StdPeriph_Driver](Libraries/STM32F4xx_StdPeriph_Driver) 保存 F407 外设驱动源码和头文件。
- [DSP](Libraries/DSP) 保存 CMSIS-DSP 的头文件和与工程软浮点 ABI 匹配的 GCC 静态库。包含 `arm_math.h` 可调用滤波、FFT 和矩阵函数。标准 C 数学函数通过 `math.h` 调用，CMake 已链接工具链提供的 `libm`。
- [CMSIS](Libraries/CMSIS) 保存 Cortex-M4 内核头文件、STM32F4 设备头文件和 F407 启动汇编。

在本目录打开 PowerShell，运行 `.\build.cmd`。脚本优先使用 PATH 中的工具，同时支持本机已安装的便携版 GCC 和 MATLAB 附带的 CMake、Ninja。换电脑时，安装 Arm GNU Toolchain、CMake 3.20 或更新版本以及 Ninja，并确保三者的可执行文件在 PATH 中。通用命令如下。

```sh
cmake -S . -B build -G Ninja "-DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake" -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

`build/atk_foc.elf` 带调试符号，`build/atk_foc.hex` 自带烧录地址，使用 `build/atk_foc.bin` 时将写入地址设为 `0x08000000`。链接脚本分配 1 MiB Flash 和 128 KiB 主 SRAM，另外的 64 KiB CCM 保留。

## 烧录

给核心板供电，将 DAPLink 的 GND、SWDIO 和 SWCLK 分别接到板上的 GND、PA13 和 PA14。在本目录打开 PowerShell 后运行：

```powershell
.\flash.ps1
```

脚本先用 `build.cmd` 增量编译，再用 pyOCD 将 `build/atk_foc.hex` 写入 STM32F407IGT6 并复位。默认 SWD 时钟为 1 MHz。本机使用已安装的 pyOCD 独立环境，其他电脑可从 PATH 调用 `pyocd.exe`，并用 `pyocd pack install stm32f407igtx` 安装芯片支持包。

可用 `.\flash.ps1 -WhatIf` 编译并预览烧录操作。多个探针同时连接时，用 `-ProbeId` 指定探针序列号。遇到 `No ACK` 时先检查目标板供电、共地和 SWD 接线，再用 `.\flash.ps1 -Frequency 100000` 以 100 kHz 重试。

## 查看串口日志

选择从内部 Flash 启动。按核心板原理图第 8 页，将 JP7 的 1–2 接通，把 PB6（USART1_TX）连接到 CH340C 的 RXD。将 USB 数据线接到标注 `USB_TTL` 的 Type-C 口，然后运行：

```powershell
.\monitor.ps1
```

脚本自动选择唯一的 CH340，以 **115200、8 数据位、无校验、1 停止位、无流控** 读取串口，并为每行加上电脑接收时间。固件运行时应每秒看到一行 `ATK_FOC`。按 Ctrl+C 退出。需要指定端口或保存日志时可使用下面的命令，将 `COM4` 换成本机的 CH340 端口。

```powershell
.\monitor.ps1 -Port COM4 -Seconds 10 | Tee-Object -FilePath .\uart.log
```
