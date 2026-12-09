# ATK_FOC

用 STM32F407IGT6 驱动 ATK-BL57H95D20E 三相永磁电机。控制板为 ATK-DMF407 V1.2，PM1 连接 ATK-PD6010B V1.0 功率板，电机侧只接 U、V、W。工程提供 Simulink 电机台架、可独立编译的 MCU 固件、五种可切换的无感观测器，以及能用 FluxScope 查看和回放的实板数据。

**当前实板验证范围（2026-12-09）**　反电势 PLL、滑模、磁链、EKF 均在正向空载 600 rpm 档接管，升至 2800 rpm 给定后降回 420 rpm，五种固件的阶梯试验均正常停机。HFI 已实现注入和解调，在凸极模型中实现低速接管。当前电机的 60、120 rpm 实测仍由 I-F 牵引。独立轴速、绝对电角度及带载低速性能仍待测量。[验证总表](文档/观测器/README.md) · [最新台架交接](HANDOFF.md)

## 从哪里开始

| 想做的事 | 入口 |
|---|---|
| 从理想转子反馈、I-F 启动一路看到实际电机转动 | [开发与验证过程](文档/从闭环仿真到无感FOC的开发与验证.md) |
| 查接线、相电流标定、ADC 触发和 PWM 时限 | [驱动适配与移植](文档/FOC驱动适配与移植.md) · [板卡原理图](板子原理图/) |
| 在 F407 上编译、烧录、点动或按键调速 | [固件说明](firmware/README.md) |
| 看三相电流、导出启动过程、重放串口采样 | [FluxScope 操作与通道表](firmware/fluxscope/README.md) |
| 接着调 HFI 或追查一次保护停机 | [交接记录、现场数据和待验证项](HANDOFF.md) |

## 实板起步

**工具与连接。** 在 Windows 上准备 Arm GNU Toolchain、CMake 3.20 或以上版本、Ninja。SWD 下载脚本使用 pyOCD。查看波形使用 FluxScope 和开发板的 USB_TTL 串口，工程默认 COM4、1 Mbaud、8N1、VOFA+ FireWater。仓库包含生成后的 C 源码，直接编译固件即可开始板上验证。[固件环境与接口](firmware/README.md) · [烧录脚本](firmware/flash.ps1)

**编译并选择观测器。** 以下 PowerShell 命令从仓库根目录开始，以 SMO 为例。显式指定方案后，ELF 与 HEX 位于 `firmware/build/SMO/`。无参数运行 `.\build.cmd` 会生成默认 EMF_PLL，输出在 `firmware/build/`。

~~~powershell
cd firmware
.\build.cmd SMO
~~~

烧录前通过串口执行 `STOP` 和 `STATUS`，确认 `drive=OFF`。在同一 PowerShell 窗口中烧录，打开 FluxScope 应用，再运行波形脚本。实际串口为 COM5 时，可将最后一行换成 `.\fluxscope.cmd --port COM5 wave`。

~~~powershell
.\flash.ps1 -Observer SMO
.\fluxscope.cmd
~~~

**核对板上版本并试转。** 在 FluxScope 的终端逐条输入 `OBS CONFIG`、`STATUS`。SMO 版应返回 `observer=SMO`，启动前查看 `drive=OFF`、`currents_valid=1` 和 `faults=0`。串口指令和按键的对应关系如下。[命令实现](firmware/main.c)

| 操作 | 行为 |
|---|---|
| KEY0 或 `START` / `STOP` | KEY0 切换启停。启动从正向 60 rpm 给定开始。串口 `STOP` 可随时关断输出。 |
| KEY1 / KEY2 或 `UP` / `DOWN` | 每档增减 60 rpm，2760 rpm 的下一档是 2800 rpm，从最高档减速回到 2760 rpm。 |
| `START TEST` | 使用与按键相同的控制路径，板端运行上限 60 s，适合串口测试。 |
| `JOG 60` / `JOG -60` | 正、反向 I-F 点动，各 500 ms 自动关断，可用来核对动作与采样。 |
| `OBS LIVE` | 读取当前或停机前最后一帧的估速、角度来源、接管次数及累计超期。结合 `drive` 判断电机是否仍在运行。 |

## 五种固件如何接管

中高速方案先以 I-F 定位并升频。达到 600 rpm 档后，反电势强度、相位残差、估速与磁场给定的差值等条件须连续满足 80 ms，观测器才参与控制。接管后速度误差调节负载角，驱动电流矢量跟随估算转子角加负载角。给定斜坡降至 480 rpm 时返回 I-F。[接管状态机](firmware/control/observers/key_pll.c)

| CMake 选项 | 在线估算方法 | 实板上如何识别 |
|---|---|---|
| `EMF_PLL`（默认） | 从电压、电流重构反电势，PLL 跟踪方向 | 中高速接管时 `source=EMF_PLL`。[算法与实测](文档/观测器/EMF_PLL.md) |
| `SMO` | 用预测电流与实测电流之差估算滑模注入量，再用 PLL 跟踪 | 中高速接管时 `source=SMO`。[算法与实测](文档/观测器/SMO.md) |
| `FLUX` | 积分电压与电阻压降之差，扣除电感磁链并校正径向漂移 | 中高速接管时 `source=FLUX`。[算法与实测](文档/观测器/Flux.md) |
| `EKF` | 在线以电角度和电角速度为状态，按反电势方向更新。停机自测另有四状态电流 EKF | 中高速接管时 `source=EKF`。[算法与实测](文档/观测器/EKF.md) |
| `HFI` | 低速注入正交电压并解调磁轴，中高速使用反电势 PLL | `hfi_windows` 增加表示正在解调，`source=HFI` 表示磁轴已参与控制。本电机低速实测为 `source=IF`。[算法与实测](文档/观测器/HFI.md) |

## 一帧电流怎样变成下一帧 PWM

1. **同步采样。** TIM1 产生 20 kHz 中心对齐 PWM，CH4 触发三个 ADC 注入转换。快环每 50 µs 得到相电流和母线电压，驱动检查采样窗口、电流及母线范围。[采样与保护](firmware/platform/stm32f407_motor.c)
2. **计算占空比。** 按键路径采用当前有效的矢量角，执行 Clarke/Park 变换、dq 电流 PI 和 SVPWM。新占空比经采样窗口及时限检查后写入 TIM1 的 CCR 预装载寄存器。实板 dq 读数使用电流矢量坐标系。[按键与点动入口](firmware/control/if_control.c) · [生成的电流控制器](firmware/control/generated/AtkIfControl.c)
3. **估算下一次反馈。** 提交后记录电流、母线和上一区间实际相间 CCR 差，每五个采样区间由 PendSV 完成一次估算，以双缓冲向快环发布反馈。FluxScope 的阶段 5 表示中高速接管，阶段 6 表示低速 HFI 接管。[在线观测器源码](firmware/control/observers/) · [CMake 方案选择](firmware/CMakeLists.txt)

## 读波形与查故障

默认全速波形以 2000 帧/s 显示三相电流、目标转速、估速和控制阶段。U/V/W 电流单位为 mA。示波器在相线对母线负端测到的是逆变器开关电压。需要查看 dq、电压与占空比时运行 `.\fluxscope.cmd live`（27 通道、500 帧/s），只看三相电流可运行 `.\fluxscope.cmd current`（4000 帧/s）。比较启动瞬态可在点动结束后执行 `.\fluxscope.cmd capture trace`，使用板上采样时间回放。[波形操作](firmware/fluxscope/README.md) · [2800 rpm 档归档波形数据](实板记录/FluxScope_2800rpm_2kHz.csv)

按键运行采用 21–25 V 母线窗口、6 A 相电流上限和 45 °C 板温上限。遇到 `ERR KEY0 blockers=…`，先保存 `STATUS` 回执和首次触发现场。故障值是位掩码，多个原因可以同时置位。`8` 查母线触发值，`16` 查触发帧的三相电流和采样掩码，`32` 查 `TIMING first` 与 TIM1/ADC 快照。修正触发条件后在停机状态执行 `CLEAR`，再查 `STATUS`。[故障位定义](firmware/platform/motor.h) · [SMO 首次写 CCR 超期记录](实板记录/观测器切换/SMO_首次时限故障.txt)

## 复现固件闭环仿真与实板回放

构建 SMO 后，在 `firmware` 目录执行以下命令。Python 需安装 `unicorn` 和 `pyelftools`。第一条在 Cortex-M4 指令模拟器中执行刚编译的固件，电机模型将相电流送回控制器，并向测试程序提供转子真值，用于检查接管、载荷阶跃、降速和过期反馈。第二条用同一 ELF 回放已采集的 +600 rpm 电流、母线及 CCR 差，可与另一种观测器在完全相同的输入上比较。

~~~powershell
python control/observers/test_key_pll.py --elf build/SMO/atk_foc.elf
python control/observers/test_key_pll.py --elf build/SMO/atk_foc.elf --replay ../实板记录/observer_mid_+600_drive.csv --direction 1
~~~

HFI 版可追加 `--salient` 运行 Ld=0.4 mH、Lq=0.6 mH 的凸极模型。实板上若要重跑正向空载阶梯，烧入对应版本、接通 FluxScope 后运行 `python fluxscope/test_observer.py SMO --port COM4`。这条命令会实际启动电机、调速至 2800 rpm 给定、降速并停机。正反向采样回放、中速角误差以及各版固件指纹见原始结果。[ELF 仿真结果](仿真结果/观测器/在线闭环.txt) · [实板串口与指纹](实板记录/观测器切换/)

## 运行 Simulink 模型

在 MATLAB R2025b 中进入 `模型` 目录，打开 `PMSM_FOC_Bench.slx` 并点击 **Run**。同目录的 `PMSM_FOC_Bench.sldd` 保存电机参数、PI 增益和默认工况。双击顶层的 `Waveforms_and_Logs`，再打开 `Speed_rpm` 查看给定和实际转速，或打开 `DQ_Currents_A` 查看 dq 电流及 q 轴电流指令。

![从左向右依次为 FOC 控制器、平均值逆变器和电机，波形记录在下方](仿真结果/model-overview.png)

### 默认 I-F 启动

点击 **Run** 后打开 `Waveforms_and_Logs/IF_Speed_rpm`，第一条曲线是旋转磁场的同步机械转速，第二条是电机模型独立反馈的机械转速。0.02 s 开始定位，约 0.17 s 开始升频，0.47 s 到达 1200 rpm。0.65 s 突加 0.05 N·m，1.20 s 结束时模型轴速为 1198.51 rpm。该工况末段有速度摆动。将负载阶跃提高到 0.33 N·m 时出现失步。

![I-F 模式下的旋转磁场、转子速度、负载角及电流](仿真结果/if-startup.png)

### 理想反馈对照工况

在模型目录运行以下命令可单次复现原始闭环。要更改点击 **Run** 的默认模式，在同名 SLDD 中编辑逻辑量 `IFMode` 并保存（true 为 I-F，false 为理想反馈）。

```matlab
m = 'PMSM_FOC_Bench';
baseline = sim(Simulink.SimulationInput(m).setVariable('IFMode',false));
```

电流环每 50 µs 更新一次。速度环每 5 个电流环周期更新一次，即 250 µs，期间保持 q 轴电流指令。仿真在 0.02 s 时从静止给定 1200 rpm，在 0.35 s 时施加 0.33 N·m 恒负载，并在 0.70 s 结束。

| 闭环指标 | 仿真结果 |
| --- | ---: |
| 启动转速峰值 | 1235.4 rpm |
| 加载后的最低转速 | 1026.2 rpm |
| 加载后回到并保持在 1200 rpm ±1% 的时间 | 13.45 ms |
| 末端转速 | 1200.0 rpm |
| 末端 q 轴电流 | 5.278 A |

![转速指令与反馈、dq 电流和负载阶跃](仿真结果/closed-loop.png)

### 从模型到生成 C

在 MATLAB 的 `模型/observers` 目录运行 `run_observer_study` 可复现四种被动观测器的正反向轨迹比较和 HFI 锁轴试验。`replay_board_capture` 会用 MATLAB 复算归档电流。部署电流环由 `模型/AtkIfDeploy.slx` 生成。修改部署模型后，在 `模型` 目录运行 `generate_if_controller` 更新 `firmware/control/generated`。离线观测器的生成入口为 `generate_observers`，4 kHz 在线实现位于 `firmware/control/observers/online_*.c`。[部署模型](模型/AtkIfDeploy.slx) · [控制器生成脚本](模型/generate_if_controller.m) · [观测器研究与生成脚本](模型/observers/)

## 电机参数与建模假设

原始资料见 [ATK-BL57H95D20E 参数表](电机资料/ATK-BL57H95D20E.heic)。采用 24 V 母线、4 个磁极（2 对极）和 210 g·cm² 的转子惯量（2.1×10⁻⁵ kg·m²）。按星形、等效正弦 PMSM 将线间电阻 0.4 Ω、线间电感 0.8 mH 分别折算为每相 0.2 Ω 和 0.4 mH，取 Ld = Lq。

将资料中的转矩常数 0.063 N·m/A 按 q 轴峰值电流解释，得到磁链 0.021 Wb。该电流口径和接法待实测确认。此 Simulink 台架的黏性摩擦系数为 2×10⁻⁵ N·m·s/rad，理想反馈模式使用模型的电角度和轴速，q 轴限幅 ±6 A。I-F 模式积分生成磁场角。两种模式都使用平均值逆变器。实板的 PWM 同步采样、功率级保护和按键启动路径见固件说明。
