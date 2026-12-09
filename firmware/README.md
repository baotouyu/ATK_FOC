# ATK_FOC STM32F407IGT6

目标为 ATK-DMF407 V1.2 的 PM1 接口和 ATK-PD6010B V1.0。上电保持功率级关闭，通过 USART1 默认发送 2 kHz 的三相电流与速度波形。`SCOPE OFF` 切换到每秒一行的文本诊断。HSI 经 PLL 产生 168 MHz 系统时钟，TIM1 和 TIM2 为 84 MHz，ADC 为 21 MHz。工程使用 Arm GCC、CMake 和 Ninja，从内部 Flash 的 `0x08000000` 启动。

## FluxScope 串口调试

打开 FluxScope，在本目录运行 `.\fluxscope.cmd`。它通过软件内置的 MCP 接口连接 COM4，载入中文通道及故障字典，并打开示波页。按 KEY0 或在软件终端输入 `jog 60` 并回车，可在第一张图看到 U/V/W 三相电流。已有记录也可直接回放。[命令、通道及实测结果](fluxscope/README.md)

## 编译

无参数构建产生默认 EMF_PLL 的 `build/atk_foc.hex`。指定方案会构建在 `build/<方案>/` 下。可选名称为 `EMF_PLL`、`SMO`、`FLUX`、`EKF`、`HFI`。PowerShell 示例选择 EKF。烧录前先查到 `drive=OFF`。

```powershell
.\build.cmd EKF
.\flash.ps1 -Observer EKF
```

直接调用 CMake 的等效命令如下。编译选择对 KEY 和 `START [TEST]` 生效。`OBS TEST` 仍可停机运行五种诊断内核。

```powershell
cmake -S . -B build/EKF -G Ninja "-DCMAKE_TOOLCHAIN_FILE=$PWD/arm-none-eabi.cmake" -DCMAKE_BUILD_TYPE=Debug -DATK_OBSERVER=EKF
cmake --build build/EKF
```

上板后执行 `OBS CONFIG` 核对固件，`OBS LIVE` 查看估速、估角、接管次数及实际来源。`mode=1/source=IF` 表示 I-F，`mode=2` 表示中高速接管，`mode=4/source=HFI` 表示低速注入接管。`source=CAPTURE` 用于诊断采集或启动前的初始状态。FluxScope 的阶段 5、6 分别对应中高速和低速 HFI 接管。[各方案操作、实板结果和故障分析](../文档/观测器/README.md)

应用入口是 [main.c](main.c)，它通过 [平台接口](platform/platform.h) 写日志和读取毫秒计数。[F407 实现](platform/stm32f407.c) 配置时钟外设、GPIO、USART1 和 SysTick。应用与控制算法通过平台接口访问硬件。CMake 编译 STM32F407IGT6 支持的驱动，链接器会移除未使用的函数。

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

## FOC 驱动适配清单

各项的 PM1 针号、接口单位、调用时序、验收方法及换芯片步骤见[《FOC 驱动适配与移植》](../文档/FOC驱动适配与移植.md)。

| 已接入的无感硬件接口 | F407 后端 |
| --- | --- |
| 日志、毫秒时基 | USART1 / PB6、PB7，1000000、8N1，双向 DMA。SysTick 1 ms |
| 三相 PWM 与采样同步 | TIM1 六路互补输出，20 kHz；CH4 触发三个 ADC 的注入序列 |
| 电流、母线、相电压、板温 | 零偏校准，三相直接采样或两相重构，三相对地电压、母线电压与 NTC 换算 |
| 快慢环与保护 | 电流环回调每 50 µs，速度环标记每五帧；CTRL_SD、BKIN、故障锁存及显式恢复 |

应用初始化后可用 `motor_read` 查看测量，集成控制器时通过 `motor_enable` 提供回调和保护限值。默认应用只开启采样与日志。[平台公共接口](platform/motor.h) · [F407 实现](platform/stm32f407_motor.c)

## 烧录

### I-F 控制器的生成与接入

在 MATLAB R2025b 中打开仓库的 `模型` 目录，运行 `generate_if_controller`，用 Embedded Coder 从 `AtkIfDeploy/AtkIfControl` 生成 C99 源码并更新 `firmware/control/generated`。再回到 `firmware` 执行 `.\build.cmd`。部署模型和参数字典单独存放，修改仿真台参数后应同步核对部署参数。[部署模型](../模型/AtkIfDeploy.slx) · [部署参数](../模型/AtkIfDeploy.sldd) · [生成脚本](../模型/generate_if_controller.m)

前台显式调用 `if_control_start(field_rpm, &limits)`。保护阈值由板级标定提供。上电继续采样及输出日志，启动函数仅在驱动关闭时重置控制器并请求使能。成功使能后，ADC 中断每 50 µs 交付一帧三相电流和母线电压，控制器输出下一更新点的三相占空比。停机使用 `motor_disable()`。[固件调用接口](control/if_control.h)

I-F 模块积分生成电角度，输入转速指令表示旋转磁场的同步机械转速。定位 0.15 s，部署电流参考按 80 A/s 上升至 4.5 A，转速斜坡为 4000 rpm/s。部署模型用单精度补偿累加推进转速和角度。按键路径叠加所选观测器及有界负载角调节器，点动保留独立的 I-F 采集路径。

| 离线验证 | 结果 |
| --- | --- |
| 原闭环台架记录 → 单精度部署模型，24,001 帧 | 最大占空比差 4.46×10⁻⁴，最大 dq 电流差 2.47×10⁻⁵ A，启动阶段逐帧一致 |
| 相同输入 → 固件 ELF 中的 Cortex-M4 控制器指令 | 对部署模型的最大占空比差 1.79×10⁻⁷，最大 dq 电流差 9.54×10⁻⁷ A。重新初始化后两次回放逐帧一致 |
| 负转速、换向、停机及变母线输入，32,001 帧 | ARM 对部署模型的最大占空比差 2.39×10⁻⁷，零母线输入的模型输出为三相 50% |
| 模拟 ADC/定时器中断通过实际驱动调用控制器 | 显式启动、运行中拒绝重新初始化、停机再启动、欠压关断通过 |

通用部署审计 17 项通过。FOC 部署审计 18 项通过，3 项提示涉及单速率调度、自定义 PI 限幅及复位，均无失败项。Model Advisor 采样时间和任务模式检查通过。指令回放用于验证数值和状态机，实板仍需测量 ADC 中断至 PWM 更新点的最坏执行时间，以及电流极性和独立关断路径。

### 下载到核心板

给核心板供电，将 DAPLink 的 GND、SWDIO 和 SWCLK 分别接到板上的 GND、PA13 和 PA14。在本目录打开 PowerShell 后运行：

```powershell
.\flash.ps1
```

脚本先用 `build.cmd` 增量编译，再用 pyOCD 将 `build/atk_foc.hex` 写入 STM32F407IGT6 并复位。默认 SWD 时钟为 1 MHz。本机使用已安装的 pyOCD 独立环境，其他电脑可从 PATH 调用 `pyocd.exe`，并用 `pyocd pack install stm32f407igtx` 安装芯片支持包。

可用 `.\flash.ps1 -WhatIf` 编译并预览烧录操作。多个探针同时连接时，用 `-ProbeId` 指定探针序列号。遇到 `No ACK` 时先检查目标板供电、共地和 SWD 接线，再用 `.\flash.ps1 -Frequency 100000` 以 100 kHz 重试。

## 查看串口日志和点动

`obs jog 600` 和 `obs jog -600` 在 900 ms 内升速并完成稳定段采样，再记录关断后 160 ms 的三相端电压。停机后用 `obs data` 可导出同一次试验的两个采样区段。[三相线实测与复算](../文档/观测器/600rpm三相线实测.md)

观测器使用 `obs test 1` 至 `obs test 5` 执行停机自测。`obs jog 60` 或 `obs jog -60` 带电点动 500 ms 并存储采样，停机后 `obs run 1` 至 `obs run 4` 用这批数据估算电角度和速度。[五种观测器、试验边界和复现步骤](../文档/观测器/README.md)

### 板载按键试机

KEY0 启停，KEY1/KEY2 每次升降 60 rpm。四种被动观测器从 I-F 起动，在 600 rpm 档连续满足 80 ms 可信条件后参与角度控制，降到 480 rpm 从当前角度继续 I-F。HFI 版另带低速注入与磁轴资格判定。各版测试都覆盖 600 至 2800 rpm 的正向空载给定。[接管策略与实测边界](../文档/观测器/README.md)

终端输入 `start` 从 60 rpm 启动并持续运行，`up` 加一档，`down` 减一档，`stop` 关断。按键与串口共用给定和保护限值。运行中重复启动返回 busy。`start test` 由板端限制最长运行 60 秒，调速不会延长时限。

在 firmware 目录用安装了 pyserial 的 Python 3 运行 `python speed_sweep.py COM4 --peak 2800`，将带电逐档升降。脚本先检查停机和采样状态，从 60 升至 120 再降回 60，然后逐档升至目标并返回。每档等待 250 ms 后查询状态。试验结束时发送 STOP 和 STATUS，串口收发原文保存在实板记录目录。故障会终止测试并保留锁存。

KEY0（PE2）短按从正向 60 rpm 磁场给定启动，再按关闭功率输出。按键启动会持续运行，串口 `STOP` 同样可以停机。KEY1（PE3）和 KEY2（PE4）在按键运行期间分别升、降一档。从 60 到 2760 rpm 每档 60 rpm，最后一档为 2800 rpm，从最高档减速回到 2760 rpm。运行中调速沿用 I-F 斜坡，只有重新启动才再次定位。串口 `key_target_rpm` 显示选定的磁场目标。

按键模式直接使用本台架的 21–25 V 母线、6 A 相电流及 45 °C 板温限值。终端的 `limits` 仅设置串口点动参数。上电保持输出关闭，稳定松开后才响应下一次按下。故障会关断输出，查看 `status` 并在故障原因消除后用 `clear` 确认。

`status` 中的 `shifted_frames` 和 `max_shift_ticks` 分别是本次运行中为取得两相采样窗口而平移 PWM 的成功帧数及最大平移量。若比较值无法在保留相间差值和有效脉宽的条件下满足两相采样，驱动锁存 4，输出 `window_fault_seq` 及三相原始 `req_ccr_*`。这些统计保留到下次成功启动或复位。

**交互终端**。双击 [terminal.cmd](terminal.cmd)，在 `foc>` 后直接输入命令并按回车。终端自动连接 USB_TTL 上的 CH340，持续显示板子日志，输入中的命令会保留。双向通信需要 JP7 的 1–2、3–4 两组跳线。若已有串口工具占用端口，先关闭该工具。

输入 `status` 查询、`stop` 关断、`help` 查看格式、`exit` 退出。点动前输入一次 `limits <母线下限mV> <母线上限mV> <相电流上限mA> <板温上限°C>`，此后在同一窗口输入 `jog <转速rpm>` 即可请求一次 500 ms 点动。保护参数只在本次终端会话中保存。也可以直接输入下表中完整的五参数命令。

选择从内部 Flash 启动。按核心板原理图第 8 页，将 JP7 的 1–2 接通，把 PB6（USART1_TX）连接到 CH340C 的 RXD。将 USB 数据线接到标注 `USB_TTL` 的 Type-C 口，然后运行：

```powershell
.\monitor.ps1
```

脚本自动选择唯一的 CH340，以 **1000000、8 数据位、无校验、1 停止位、无流控** 连接并发送 `SCOPE OFF`，每秒显示一行带电脑接收时间的诊断。旧固件可指定 `-BaudRate 115200`。按 Ctrl+C 退出。需要指定端口或保存日志时可使用下面的命令，将 `COM4` 换成本机的 CH340 端口。

```powershell
.\monitor.ps1 -Port COM4 -Seconds 10 | Tee-Object -FilePath .\uart.log
```

双向通信需要 JP7 的 1–2、3–4 两组跳线。关闭占用同一 COM 口的监视窗口，再发送状态查询。

```powershell
.\monitor.ps1 -Port COM4 -Command STATUS -Seconds 2
```

收到 `OK STATUS` 表示收发通路都已接通。诊断行显示 `drive=OFF`（已关断）、`ARMING`（等待有效采样和 PWM 更新）或 `RUNNING`（已使能输出）。`currents_valid=1` 表示该帧电流采样有效。首次试转前，用万用表核对母线读数，并核实相电流极性、硬件关断和台架允许的保护阈值。

使用其他支持换行发送的串口终端时，可按下表输入大写命令。脚本单次发送时，将完整命令作为 `monitor.ps1 -Command` 的一个字符串参数。

| 命令 | 行为 |
| --- | --- |
| `JOG <rpm> <母线下限mV> <母线上限mV> <相电流上限mA> <板温上限°C>` | 五个参数均为十进制整数。带符号转速指定旋转磁场方向。通过使能检查后最多点动 500 ms，从接受请求开始计时，由 TIM1 更新中断关断，断开串口也会到时关断。 |
| `STOP` | 立即请求关闭输出。 |
| `TRACE` | 停机后导出最近一次接受的点动或计时试验。交互终端输入 `trace` 会把 CSV 和同次导出的计时记录写入仓库的 `实板记录` 目录。保存完成后再发下一条点动命令。 |
| `TIMING <rpm> <母线下限mV> <母线上限mV> <相电流上限mA> <板温上限°C>` | 保持 PF10 和 MOE 关闭，运行同一控制器和保护，最长 500 ms。在交互终端输入 `limits` 后可用 `timing 60`。 |
| `CLEAR` | 在停机且故障条件解除后确认锁存故障。下次点动仍需重新发送命令。 |

命令中的电流是**相电流保护上限**，单位为 mA。当前 I-F 模型的定位电流参考会上升到 5.5 A。台架允许的试验电流低于该参考时，应先降低模型参考并重新生成固件。首次试转时固定电机、脱开负载，使用限流电源并保留现场断电手段。

波形时间从首个成功提交的控制帧开始。145–170 ms 窗口按 50 µs 逐帧保存，其余时间每 1 ms 保存一帧。CSV 中 `field_mrpm`、`angle_urad` 分别为磁场同步机械转速和指令电角度，`measured_mask` 的低三位依次标记 U、V、W 的直接采样，`ccr_ticks` 为该帧写完 CCR 后的 84 MHz 定时器余量。同名 TXT 中的 `min_ccr_ticks` 覆盖全部提交帧。

`OK JOG 500ms` 表示请求已接受，实际转动由现场观察或独立测速确认。`ERR JOG blockers=N` 给出使能被拒绝的原因，`faults=N` 给出锁存故障。两者使用同一组位值，可相加：1 时钟、2 硬件刹车、4 采样、8 母线、16 相电流、32 控制超时、64 命令或阈值、128 板温。
