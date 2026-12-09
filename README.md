# ATK_FOC

本项目包含 ATK-BL57H95D20E 的 Simulink 台架和 STM32F407IGT6 实板驱动。实板只接 U/V/W 三相线。按键运行从 I-F 定位起步，电流环以 20 kHz 运行，观测器以 4 kHz 估算转子状态。满足接管条件后，估算角和速度参与电流矢量角控制。

## 在实板上使用

在 `firmware` 目录执行以下命令可切换为滑模方案。烧录前先在串口执行 `STOP`、`STATUS`，确认功率级为 OFF。

```powershell
.\build.cmd SMO
.\flash.ps1 -Observer SMO
.\fluxscope.cmd
```

还有 `EMF_PLL`（默认）、`FLUX`、`EKF`、`HFI` 四个选项。KEY0 启停，KEY1 加速，KEY2 减速，给定范围为正向 60–2800 rpm。串口 `OBS CONFIG` 显示板上版本，`OBS LIVE` 的 `source` 显示当时参与控制的角度来源。停机后保留最近一帧诊断。[固件说明](firmware/README.md) · [FluxScope 通道和命令](firmware/fluxscope/README.md)

反电势 PLL、滑模、磁链和 EKF 均已在空载正向从 600 rpm 接管并升到 2800 rpm 给定，再降到 420 rpm 退回 I-F。HFI 已在凸极模型中完成低速接管，实机在 60、120 rpm 使用 I-F，600 rpm 以上使用反电势 PLL。实板速度列记录观测器估值。五个独立分册分别给出模型、在线算法、参数、串口原文和适用边界。[观测器验证总表及分册](文档/观测器/README.md)

## 运行 Simulink 模型

STM32F407IGT6 的固件源码、标准库和脚本在 [firmware](firmware/README.md)，入口是 [main.c](firmware/main.c)。

换电脑或开新会话时，从[项目交接](HANDOFF.md)查看已验证的基线和下一步任务。

从现有模型复现到 I-F 启动、上板拖动和无感观测器接管的操作顺序、波形及验收方法见[开发与验证过程文档](文档/从闭环仿真到无感FOC的开发与验证.md)。

在 MATLAB R2025b 中进入 `模型` 目录，打开 `PMSM_FOC_Bench.slx` 并点击 **Run**。同目录的 `PMSM_FOC_Bench.sldd` 保存电机参数、PI 增益和默认工况。双击顶层的 `Waveforms_and_Logs`，再打开 `Speed_rpm` 查看给定和实际转速，或打开 `DQ_Currents_A` 查看 dq 电流及 q 轴电流指令。

![从左向右依次为 FOC 控制器、平均值逆变器和电机，波形记录在下方](仿真结果/model-overview.png)

## 默认运行 I-F 启动

点击 **Run** 后打开 `Waveforms_and_Logs/IF_Speed_rpm`，第一条曲线是旋转磁场的同步机械转速，第二条是电机模型独立反馈的机械转速。0.02 s 开始定位，约 0.17 s 开始升频，0.47 s 到达 1200 rpm。0.65 s 突加 0.05 N·m，1.20 s 结束时实测 1198.51 rpm。该工况末段有速度摆动。将负载阶跃提高到 0.33 N·m 时出现失步。

![I-F 模式下的旋转磁场、转子速度、负载角及电流](仿真结果/if-startup.png)

## 理想反馈对照工况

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

## 电机参数与建模假设

原始资料见 [ATK-BL57H95D20E 参数表](电机资料/ATK-BL57H95D20E.heic)。采用 24 V 母线、4 个磁极（2 对极）和 210 g·cm² 的转子惯量（2.1×10⁻⁵ kg·m²）。按星形、等效正弦 PMSM 将线间电阻 0.4 Ω、线间电感 0.8 mH 分别折算为每相 0.2 Ω 和 0.4 mH，取 Ld = Lq。

将资料中的转矩常数 0.063 N·m/A 按 q 轴峰值电流解释，得到磁链 0.021 Wb。该电流口径和接法待实测确认。此 Simulink 台架的黏性摩擦系数为 2×10⁻⁵ N·m·s/rad，理想反馈模式使用模型的电角度和轴速，q 轴限幅 ±6 A。I-F 模式积分生成磁场角。两种模式都使用平均值逆变器。实板的 PWM 同步采样、功率级保护和按键启动路径见固件说明。
