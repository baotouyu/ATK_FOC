# ATK_FOC 项目交接

**2026-12-09 实板进度**。旧固件第一次 `jog 60` 后锁存故障 32。已在输出关闭时复现、捕获首帧并修复。修复版带电接受 `jog 60`，现场确认轴有点动，随后串口上报 `drive=OFF faults=0`。

后续 `jog -60` 在定位结束时触发写 CCR 前的保护。最终版已缩短电角度归一化计算，现场连续反向请求均获接受，复测结束 `drive=OFF faults=0`。对应快照及最终 HEX 指纹见下方反向点动记录。

## 故障 32 首帧与修复验证

COM4 接手时确认 `drive=OFF faults=32`。旧固件没有首因快照。以下首帧来自同一板卡、相同保护参数和 60 rpm 指令的复现实验。计时命令经过点动的 ADC、控制器、CCR、TIM1 和保护路径，PF10 及 MOE 保持关闭。

```text
TIMING gates_inhibited=1 commits=0 first=3 state=2 seq=26023 ready=0 stage=1 adc_csr=789516 adc_cnt=1509 adc_to_call=1230 adc_to_trip=1546 cnt=43 down=0 uif=1 moe=0 gate=0
```

- 首因在 `TIM1_UP_TIM10_IRQHandler` 的 `state == MOTOR_RUNNING && !frame_ready` 分支。ADC 入口的 CSR 为 `0x000C0C0C`，三组 JEOC 全部置位。控制器已进入，谷值中断抢占时还没有返回，三相 CCR 提交数为零。谷值入口在清 UIF 前采集，CNT=43，向上计数，UIF=1。
- TIM2 以 84 MHz 连续计时。ADC 入口 TIM1 CNT=1509，到谷值约 17.96 µs。经过 1230 计数（14.64 µs）才进入控制器，距谷值约 3.32 µs。1546 计数（18.40 µs）是到谷值中断入口的时间，包含中断响应。该诊断版 HEX SHA-256 为 `b4406ccb2bf90f097b1fff64baf43c154a621157fab9ebab634abc3a21db59c5`。
- 改用一次 ADC 公共状态读取和直接访问注入数据寄存器后，到控制器入口缩短至 644 计数，首帧仍超期。提速后使用库函数限幅的版本提交 3001 帧，在定位转向斜坡时触发 CCR 写前保护，CNT 仅余 61。最终将 CPU 设为 168 MHz，两路 APB 均为 42 MHz，TIM1/TIM2 仍为 84 MHz，ADC 仍为 21 MHz。控制器使用内联浮点限幅，保留非数检查及原 168 计数写前门限。
- 修复版 HEX SHA-256 为 `d8964992e36a40a14227c7f91496af8d2658d616a1eda0aa0e7d980735c378c2`，按 HEX 有效地址在停核状态下逐字节回读通过（25160 字节）。修复版 `timing 1` 在输出关闭下跑满 500 ms，提交 9997 帧，最小写后余量 311 计数（3.70 µs），结束 `drive=OFF faults=0`。
- `timing 60` 的两次试验分别提交 4614、4612 帧，均由故障 4 关断。两次最小写后余量均为 205 计数（2.44 µs），未触发 32。第二次停机回读最后一帧的三相占空比约为 0.960、0.841、0.040，仅一相低于有效采样上限 0.840；PF10 及 MOE 均为零。关断输出时电机没有电流跟随，控制器请求的电压会升高。

`status` 可读取最近一次接受的指令对应的计时记录。首因 1 表示写 CCR 超期，2 表示 ADC 发现上一帧未消费，3 表示谷值缺帧。最小余量为写完第三个 CCR 后读取的 TIM1 下降计数。各段相对时间单位均为 1/84 µs；谷值时间戳取自中断入口。记录保留至下次成功启动或复位。

已对修复版 ELF 做 Cortex-M4 指令回放。分别制造三个时序分支，确认各首因独立锁存，后续中断和被拒请求都保留现场。刹车、母线、温度、电流、采样窗、非法占空比、显式清故障、停机再启及关断计时到期的驱动回归通过。24,001 帧合成输入含正反转和停机，与已有控制器 ELF 对照，三相占空比、dq 电流及四路启动状态逐帧一致。

带电验收使用 21–25 V、6 A、45 °C 的原保护参数。首次重试读回 `start_blockers=4`，沿用上述关断计时留下的采样故障锁存。现场执行 `clear` 收到 `OK CLEAR` 后，再执行 `jog 60` 收到 `OK JOG 500ms`，操作者确认轴有点动，随后串口持续显示 `drive=OFF faults=0`。后续点动刷新了固件中最近一次运行的统计，60 rpm 带电这一轮的提交总数和最小余量没有单独留存。上方 205 计数来自输出关闭的同指令测试。现场没有独立测速记录。

后续单独记录了一次带电 `jog 60`。现场观察到点动，固件接受 500 ms 请求，运行中采样有效，结束后持续报告 `drive=OFF faults=0`。对应的原始计时行为

```text
TIMING gates_inhibited=0 commits=9985 min_ccr_ticks=161 min_seq=13767315 min_adc_to_call=368 min_adc_to_control=1276 min_adc_to_ccr=1380 min_adc_to_valley_irq=1568 first=0
```

共提交 9985 帧。余量最小的第 13767315 帧从 ADC 中断入口到控制器调用、控制器返回、三相 CCR 写完和谷值中断入口，分别为 4.38、15.19、16.43 和 18.67 µs。写完后的 TIM1 读数为 161，距硬件谷值约 1.92 µs。168 计数保护在写入前检查。转轴方向、位移和实速尚待独立测量。

## 反向点动在定位结束时再次触发 32

正向通过后的版本（HEX 哈希以 `d8964992` 开头）第一次接受 `jog -60` 后锁存故障，第二次请求返回 `ERR JOG blockers=32`。从串口读取的带电首帧如下。

```text
TIMING gates_inhibited=0 commits=3001 min_ccr_ticks=639 min_seq=16960265 min_adc_to_call=376 min_adc_to_control=794 min_adc_to_ccr=898 min_adc_to_valley_irq=1564 first=1 state=2 seq=16962105 ready=0 stage=2 adc_csr=789516 adc_cnt=1543 adc_to_call=368 adc_to_control=1314 adc_to_trip=1414 cnt=153 down=1 uif=0 moe=1 gate=1
```

首因是 `apply_duty` 的 CCR 写前门限。此前已提交 3001 帧，约 150 ms。故障帧三个 ADC 的 JEOC 均置位，控制器已经返回。TIM1 向下计数，UIF=0，MOE 和 PF10 均已使能。写前剩 153 个计数（1.82 µs），比门限少 15 个计数（0.18 µs）。此帧没有写 CCR。清除锁存后，保持输出关闭执行 `timing -60`，同样在 3001 帧后由首因 1 关断，写前 CNT=145。

修复针对定位结束后才执行的电角度归一化。在生成控制器专用的 `control/if_math.h` 中，绝对值小于正周期的输入直接返回同值余数，0 至 2 之间的正数使用硬件截断取整，其他情况保留库函数。原保护门限仍为 168。修复版 HEX 的 SHA-256 为 `d3c8865bfec301c6d42583c81ca50c9c942f60eb37f9895501a1b6a5ea31807b`，25288 个有效字节全部回读一致。

关断输出复测 `timing -60` 已提交 4615 帧，最小写后余量 197 计数（2.35 µs），随后因采样保护 4 结束。`timing -1` 和 `timing 1` 各运行完整 500 ms，分别提交 9984、9991 帧，均以 `faults=0` 结束。再次运行全部驱动保护回归和 24001 帧 ARM 指令数值回放通过。

带电复测在串口看到四次 `jog -60` 均返回 `OK JOG 500ms`，中间穿插一次 `jog 60`。最近一次反向从 `drive=RUNNING faults=0` 回到 `drive=OFF faults=0`。后续指令已刷新计时统计，本组反向带电试验的最小余量未单独留存；197 计数属于上述关断测试。

## 新 Codex 终端从这里接手

在本机打开 `C:\Users\29110\Desktop\ATK_FOC`。本次联调从 `4fa987b` 开始。可用 `git log -1` 核对检出版本，再按反向点动记录中的最终 HEX 指纹核对构建结果。

> 正反向空载点动已通过。下一步保存启动波形，重点看 150 ms 定位结束到旋转开始时的电流跟随与 CCR 提交余量。保留现有保护和点动终端，全程中文。

## 实板点动记录

- **硬件和软件**。ATK-DMF407 V1.2（STM32F407IGT6），PM1 接 ATK-PD6010B V1.0，电机 ATK-BL57H95D20E。采用无感 I-F 启动，Simulink 已生成 C 并接入 ADC 快环。84 MHz 系统时钟，20 kHz 中心对齐 PWM，电流环周期 50 µs。当前定位时间 150 ms，电流给定以 80 A/s 升至 5.5 A。硬件映射和离线验证结果见项目资料。[驱动适配](文档/FOC驱动适配与移植.md) · [固件说明](firmware/README.md)
- **烧录与终端**。此前已编译、烧录并按 HEX 有效地址回读校验。交接时本地 `firmware/build/atk_foc.hex` 的 SHA-256 为 `57926D9B682932AB7AE3C947DB3AFADDA6A02B7C8A9E808E3742C6150999FEFB`。双击 `firmware/terminal.cmd` 可通过 COM4（USB_TTL，115200 8N1）查看日志、输入命令。已有 `foc>` 窗口时在该窗口输入 `status` 即可。[交互终端](firmware/terminal.cmd)
- **现场条件**。用户在同一窗口输入的保护值依次为母线 21–25 V、相电流上限 6 A、板温上限 45 °C。日志中的母线约 22.9–23.1 V，板温约 21.5–21.7 °C，停机时电流接近零且采样有效。最近一次上报状态为输出关闭、故障 32 锁存。限值是本次终端会话的设置。

以下摘自用户提供的串口记录，保留两次点动的先后顺序。

```text
foc> limits 21000 25000 6000 45
本次点动保护参数：21000 25000 6000 45
ATK_FOC drive=OFF bus_mV=23027 currents_valid=1 iu_mA=-6 iv_mA=-2 iw_mA=-15 board_cC=2170 faults=0
foc> jog 60
OK JOG 500ms
ATK_FOC drive=OFF bus_mV=22987 currents_valid=1 iu_mA=13 iv_mA=17 iw_mA=11 board_cC=2167 faults=32
foc> jog 60
ERR JOG blockers=32
ATK_FOC drive=OFF bus_mV=22967 currents_valid=1 iu_mA=-6 iv_mA=-9 iw_mA=-2 board_cC=2151 faults=32
```

`OK JOG 500ms` 表示固件接受了请求。点动后的第一行已经是关断状态，所示相电流取自关断后的采样。串口记录无法确定输出持续时间、点动期间峰值电流、转轴位移或速度。第二次请求在使能检查处读到已锁存的 `32`。[命令处理](firmware/main.c) · [故障位定义](firmware/platform/motor.h)

## 故障 32 的排查入口

原固件有下表三处检查，共用同一时序故障位。修复版可用 `rg -n 'timing_trip\(TIMING_' firmware/platform` 定位各个首因分支。[F407 驱动实现](firmware/platform/stm32f407_motor.c)

| 触发位置 | 当前代码的判断 |
| --- | --- |
| `apply_duty`，写三相 CCR 预装载值前 | TIM1 更新标志已置位，或 `CNT < 168`，进入预留给写寄存器的最后 2 µs 窗口。 |
| `ADC_IRQHandler`，一帧采样完成后 | 采样保护检查通过，但 `frame_ready` 仍为真，上一帧就绪标志尚未被谷值更新消费。 |
| `TIM1_UP_TIM10_IRQHandler`，谷值更新时 | 状态为 `MOTOR_RUNNING` 且 `frame_ready` 为假，本次更新未收到就绪帧。 |

1. **先留下首次触发现场。** 在驱动中为三个分支各设原因编号。在 `trip()` 关闭输出、清除就绪标志之前锁存首个原因、运行状态、采样序号、`frame_ready`、TIM1 的 `CNT`、计数方向与更新标志。更新中断入口会清除 UIF，若要还原入口状态，应在清标志前采集。由前台 `status` 打印快照，中断只记录数据。
2. **测实际时间余量。** 用 DWT 周期计数或示波器标记 ADC 中断入口、控制器返回、三相 CCR 写完、TIM1 谷值更新。TIM1 更新中断优先级高于 ADC，需特别检查 `ARMING → RUNNING` 后的第一帧。50 µs 是整个 PWM 周期，控制器可用时间取决于 ADC 完成到下一谷值之间的间隔。已有离线回放覆盖数值和状态机，实板这段时间尚待测量。
3. **验证修复。** 先在功率输出关闭时验证采样和计时，再由现场在原保护条件下点动。保存首次故障快照或成功运行的最小时间余量，记录轴的实际动作，核对 500 ms 到时后 `drive=OFF faults=0`。定位期间保留时序保护，当前串口记录尚不能支持调整电流 PI 或放宽限值。

## 在另一台电脑复现仿真基线

1. 使用有权访问私有仓库的 GitHub 账号。首次下载运行 `gh repo clone baotouyu/ATK_FOC`。已有本地副本时，在仓库根目录运行 `git status -sb`，确认当前在 `main` 并处理本地改动后，用 `git pull --ff-only` 同步。
2. 已验证的环境为 MATLAB/Simulink R2025b。在 MATLAB 中将当前目录设为克隆后的仓库根目录，执行下面三行。模型与同名数据字典都在 `模型` 目录，无需准备工作区变量。

   ```matlab
   cd('模型')
   open_system('PMSM_FOC_Bench','window')
   out = sim(Simulink.SimulationInput('PMSM_FOC_Bench'));
   ```

3. 默认打开 `Waveforms_and_Logs/IF_Speed_rpm`，对照磁场斜坡与转子实速。I-F 默认加载 0.05 N·m，1.20 s 末端为 1198.51 rpm。以 `sim(Simulink.SimulationInput('PMSM_FOC_Bench').setVariable('IFMode',false))` 可复现下表的理想反馈基线。[I-F 实际波形](仿真结果/if-startup.png)

| 理想反馈工况 | 已验证的结果 |
| --- | --- |
| 0.02 s 从静止给定 1200 rpm | 启动峰值 1235.41 rpm |
| 0.35 s 突加 0.33 N·m 负载 | 最低 1026.23 rpm，13.45 ms 后回到并保持在目标 ±1% |
| 0.70 s 仿真结束 | 转速 1200.00 rpm，q 轴电流 5.278 A |

## 已做的设计决定

- 工程采用双文件。控制结构在 SLX，电机参数、PI 增益和默认工况在同名 SLDD。电机为 ATK-BL57H95D20E，24 V、2 对极。当前电流环周期 50 µs，速度环周期 250 µs。[模型](模型/PMSM_FOC_Bench.slx) · [数据字典](模型/PMSM_FOC_Bench.sldd)
- 用户认可当前画法。顶层从左向右依次为 `FOC_Controller`、`Average_Inverter` 和 `PMSM_Plant`。长反馈线使用带物理量和单位的本地标签，波形与记录集中在下方。布局整理前后，速度、dq 电流和占空比的 14,001 个采样点逐点一致。[顶层总览](仿真结果/model-overview.png)
- 理想反馈模式从 `PMSM_Plant` 取得真实电角度和真实转速。电机按星形对称、表贴式 PMSM 建模，转矩常数暂按 q 轴峰值电流解释。接法和电流口径待实测确认。当前固件已实现三相电流采样、同步 PWM 和硬件刹车接入，实际采样极性与独立关断路径仍需实测确认。[电机资料](电机资料/ATK-BL57H95D20E.heic)

## 仿真回归与后续里程碑

1. 按过程文档第 2 节复现 I-F 的默认工况、不同初始角、停机再启动和突加负载。当前参数在 0.33 N·m 阶跃下会失步，切勿把该测试点当成已验证的上板能力。
2. 在相同的 21–25 V、6 A、45 °C 保护条件下，分别保存一次正反向空载点动波形。按帧记录 I-F 阶段、指令电角度、三相电流、dq 电流给定与反馈及写 CCR 后的时间余量。用 RAM 缓冲并在停机后导出。保留同次 `status`，结合轴端标记或独立测速核对定位后的转向和位移。
3. 实机基础驱动验证后，再进入观测器的仿真、旁路观察和接管验证。

原电脑用于辅助编辑的三个技能为 `embedded-foc-simulink-codegen`、`simulink-readable-modeling` 和 `simulink-model-auditor`。新电脑如需用 Codex 直接编辑 Simulink，可另外配置 MATLAB 连接器和这些技能。[技能来源](https://github.com/YANG985-CMD/embedded-foc-simulink-codegen)
