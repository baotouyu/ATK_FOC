# STM32F407IGT6 Hello World

在 ATK-DMF407 V1.2 核心板上复位后立即通过 USART1 发送 `Hello, world!`，此后约每秒发送一行。工程采用 GNU Arm GCC、CMake 和 Ninja，启动地址为内部 Flash 的 `0x08000000`。默认使用复位后的 HSI 16 MHz，时钟配置和串口输出均独立于外部晶振。

## 编译

工程使用 ST 的 STM32F4 标准外设库 V1.8.0。GPIO、RCC 和 USART 配置使用 SPL 函数，1 ms 节拍使用 CMSIS 的 `SysTick_Config`。仓库附带所需源码和 GCC 启动文件，克隆后可离线构建。[库版本与来源](../vendor/stm32f4-spl/README.md)

在本目录打开 PowerShell，运行 `.\build.cmd`。脚本优先使用 PATH 中的工具，同时支持本机已安装的便携版 GCC 和 MATLAB 附带的 CMake、Ninja。换电脑时，安装 Arm GNU Toolchain、CMake 3.20 或更新版本以及 Ninja，并确保三者的可执行文件在 PATH 中。通用命令如下。

```sh
cmake -S . -B build -G Ninja "-DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake" -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

`build/hello_world.elf` 带调试符号，`build/hello_world.hex` 自带烧录地址，使用 `build/hello_world.bin` 时将写入地址设为 `0x08000000`。链接脚本分配 1 MiB Flash 和 128 KiB 主 SRAM，另外的 64 KiB CCM 保留。

## 观察输出

1. 使用 SWD 下载器将 HEX 写入核心板，选择从内部 Flash 启动。Hello World 仅需核心板、下载器和串口连接。
2. 按核心板原理图第 8 页，将 JP7 的 1–2 接通，把 PB6（USART1_TX）连接到 CH340C 的 RXD。将 USB 数据线接到标注 `USB_TTL` 的 Type-C 口。
3. 打开 CH340 对应的 COM 口，设置 **115200、8 数据位、无校验、1 停止位、无流控**。复位后应每秒看到一行 `Hello, world!`。若已有 COM 口但没有字符，先核对 JP7 的 1–2 和所用 USB 口。
