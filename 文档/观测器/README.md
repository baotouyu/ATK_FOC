# 三相线无感 FOC 观测器

ATK-BL57H95D20E 只接 U/V/W 三根相线。表中实板数值取正向空载 2800 rpm 给定档的一次串口快照。角度 RMS 在仿真中以独立转子真值计算。各份串口记录首行给出 HEX 的 SHA-256。

| CMake 选择及分册 | 中高速角度来源 | 2800 档估速 rpm | 模型中速角度 RMS | 写后最小余量（84 MHz tick） | 串口原文 |
|---|---|---:|---:|---:|---|
| [EMF_PLL](EMF_PLL.md) | EMF_PLL | 2802.1 | 1.85° | 403 | [记录](../../实板记录/观测器切换/EMF_PLL.txt) |
| [SMO](SMO.md) | SMO | 2800.4 | 1.86° | 405 | [记录](../../实板记录/观测器切换/SMO.txt) |
| [FLUX](Flux.md) | FLUX | 2831.8 | 0.19° | 399 | [记录](../../实板记录/观测器切换/FLUX.txt) |
| [EKF](EKF.md) | EKF | 2799.3 | 1.46° | 407 | [记录](../../实板记录/观测器切换/EKF.txt) |
| [HFI](HFI.md) | EMF_PLL | 2800.0 | 1.85° | 387 | [记录](../../实板记录/观测器切换/HFI.txt) |

HFI 在凸极模型 60 rpm 时接管，角误差 RMS 为 0.82°。本电机在 60 和 120 rpm 的实板试验中，低速接管次数均为零。`observer=HFI source=IF` 表示 I-F 牵引，`source=EMF_PLL` 表示中高速反电势接管，`source=HFI` 表示注入磁轴参与驱动。[仿真与回放输出](../../仿真结果/观测器/在线闭环.txt)

## 从模型到在线固件

原始 MATLAB 算法以 50 µs 为周期，用于比较模型真值和停机回放。在线实验直接运行 Cortex-M4 编译产物。20 kHz 快环在 PWM 提交后保存电流、母线和上一区间的实际 CCR 相间差。PendSV 每五个区间算一次，4 kHz 双缓冲向快环发布反馈。各方案共享原电流 PI、SVPWM、斜坡与故障关断。EKF 的在线状态和离线状态不同，HFI 另有低速注入及磁轴资格判断。[算法目录](../../firmware/control/observers) · [控制器接入点](../../firmware/control/if_control.c)

中高速接管需要连续 80 ms 满足幅值、相位、速度与指令角的一致性条件。接管后速度误差改变有界负载角，电流矢量跟随估算转子角加负载角，d/q 电流显示在这个矢量坐标系中。接管时反馈年龄超过 10 个 ADC 周期会关断，连续 10 ms 估速可信度不足亦会关断。HFI 使用独立的低速窗口、失锁退出与升速交接条件。停机后保留最近一次运行诊断。[公共接管代码](../../firmware/control/observers/key_pll.c)

## 复现实验

从 `firmware` 目录选择同一方案编译、仿真和烧录。仿真 Python 环境需安装 `unicorn` 和 `pyelftools`。实板脚本经已启动的 FluxScope 操作串口，默认 COM4、1 Mbaud、FireWater。每条 UP/DOWN 对应一次 KEY1/KEY2。START TEST 带板端 60 s 超时，脚本在退出时发送 STOP 并复核 OFF。

~~~powershell
.\build.cmd EKF
python control/observers/test_key_pll.py --elf build/EKF/atk_foc.elf
python control/observers/test_key_pll.py --elf build/EKF/atk_foc.elf --replay ../实板记录/observer_mid_+600_drive.csv --direction 1
python control/observers/test_key_pll.py --elf build/EKF/atk_foc.elf --replay ../实板记录/observer_mid_-600_drive.csv --direction -1
.\flash.ps1 -Observer EKF
python fluxscope/test_observer.py EKF --port COM4
~~~

闭环仿真从固件的实际占空比推进 23 V 平均逆变器及 PMSM，取 2 对极、0.2 Ω、0.4 mH、0.021 Wb、惯量 2.1×10⁻⁵ kg·m²、黏性阻尼 0.0002 N·m·s/rad，0.85 s 后增加 0.01 N·m 负载。检查 600/720 rpm 接管、过期反馈拒绝、降至 420 rpm 退出及三相峰值小于 6 A。HFI 另执行 `python control/observers/test_key_pll.py --elf build/HFI/atk_foc.elf --salient`，设 Lq=0.6 mH 并检查 60 rpm 稳态低速接管。±600 rpm 实板回放取 4096 帧的末 100 ms 做均值及总体标准差。反向数据来自点动采样；在线按键已测试的范围为正向空载。[闭环仿真](../../firmware/control/observers/test_key_pll.py) · [实板测试脚本](../../firmware/fluxscope/test_observer.py)

## 调试时发现的提交时限问题

SMO 首轮 600 rpm 档接管后锁存 `faults=32`。首帧序号 80962，触发位置为 `apply_duty()` 的 `TIMING_CCR_DEADLINE` 分支。ADC 入口 `CSR=0x0C0C0C`、`CNT=1437`，三个注入组均已完成。控制回调已经返回，`stage=2 ready=0`。TIM1 向下计数，`CNT=157 UIF=0 MOE=1 gate=1`，低于写前要求的 168 tick。ADC 入口至调用、控制返回、锁存分别用 370、1204、1306 tick。当时观测器 `late=0`。首帧定位到写前超期，入口延迟的具体中断来源仍未知。[故障原文](../../实板记录/观测器切换/SMO_首次时限故障.txt)

工程将已归一化电角度的三角计算缩到 ±π/4 区间，特殊输入保留 libm 处理。读取状态时允许 ADC 抢占，复制跨帧时重读。复测五种固件升到 2800 给定并回到 420，均为 `first=0 late=0 faults=0`。最小写后余量 387–407 tick（4.61–4.85 µs）。原写前 168 tick 门限、21–25 V、6 A、45 °C、采样窗和 BKIN 保护继续启用。[控制数学](../../firmware/control/if_math.h) · [保护与首帧记录](../../firmware/platform/stm32f407_motor.c)

## 早期模型与停机回放记录

下文记录在线接管开发前的模型、停机自测和回放固件。当前可下载版本和试验结果见上表。

## 仿真与实现

在 MATLAB R2025b 中切到仓库的 `模型/observers`，依次执行以下命令。第一项在现有 Simulink 电机台架的临时副本中记录三相电流和占空比，然后在 MATLAB 中逐采样运行四个离散观测器。HFI 用单独的 MATLAB 离散锁轴电感模型。原台架 SLX 可继续用于 I-F 对照。第二项复算本次归档的实板采样。第三项使用 MATLAB Coder 和 Embedded Coder，将相同的单精度算法生成为 Cortex-M 可编译的 C。

```matlab
results = run_observer_study();
board = replay_board_capture();
generate_observers();
```

比较时把上一周期的有效占空比换算为 αβ 电压，母线取 23 V，控制周期 50 µs，电流给定 4.5 A。使用两次独立的正、反向起步，给定从 60 到 600、2800，再降回 600、60 rpm。相电阻、电感和磁链分别取 0.2 Ω、0.4 mH、0.021 Wb。真实角度和速度仅用于计算误差。低速反电势弱，在 60 rpm 给定下扰动试验已出现明显角差。600 和 2800 rpm 两个采样档用于比较算法，连续的最低可靠接管速度、带载与过零重锁仍待测定。[正向仿真](../../仿真结果/观测器/observer_+1.png) · [反向仿真](../../仿真结果/观测器/observer_-1.png)

## 板端复现

1. 在 `firmware` 中运行 `.\build.cmd`。确认台架停机后可用 `.\flash.ps1` 下载。交互终端用 `terminal.cmd` 打开，先执行 `status`。最终分模块固件 HEX 的 SHA-256 为 `57186f37f18a17f15701a27bdc6769b27443bc761ab7138a4eafbe8c30d8238d`，39192 个有效字节回读相同。
2. 停机时分别执行 `obs test 1` 至 `obs test 5`。前四项生成已知的正反向 600 rpm 合成数据，第五项只运行磁轴解调。检查每行的 `pass=1`。
3. 空载执行一次 `obs jog 60`，等待 500 ms 自动关断，再执行 `status`。功率级启用期间沿用 21–25 V、6 A、45 °C、刹车和原有时序保护。采集时刻约为启动后 175–380 ms。每帧保存三相电流、对应周期两组 CCR 差和母线电压。下一次观测器点动会覆盖 RAM。
4. 停机后依次执行 `obs run 1` 至 `obs run 4`。同一批数据可重复回放。检查帧数、数值有效标志、末帧估速和执行时间。反向使用 `obs jog -60` 后重复步骤 3、4。`finite=1` 只检查末帧数值是否有限。

## 实测与下一步

F407 正、反向点动分别提交 9983、9984 帧，最小写后余量为 235、201 个 TIM1 计数（2.80、2.39 µs），均返回 OFF、faults=0。四种被动算法的板端合成输入单帧平均耗时约 14.0–36.3 µs，明显大于这些最小写后余量。本版在停机前台回放。移入在线控制前，需要重新安排运算周期并实测 ADC 至 CCR 的最坏提交余量。[板端源码](../../firmware/control/observers/observer_bench.c) · [串口原文](../../实板记录/observer_20261209.txt)

F407 与 MATLAB 对八组带电采集回放给出一致的整数末帧 rpm。60 rpm 正向采集的末帧速度在 122–302 rpm 之间，反向在 −307 至 −121 rpm 之间。末帧只是 204.8 ms 记录中的一个瞬间。ADC 电流配合 CCR 和母线重构电压，尚未计入死区和器件压降，也没有同步测得的转子真值。下一轮应在稳定中速同时采集独立转速或编码器电角度，与估算误差及执行时序一起确定接管条件。[实板回放曲线](../../仿真结果/观测器/board_replay.png) · [正向原始帧](../../实板记录/observer_capture_+1.csv) · [反向原始帧](../../实板记录/observer_capture_-1.csv)


归档的两份原始采样来自首轮采集版（HEX 指纹以 816f9d1c 开头）。最终版将生成 C 的每种观测器保留为独立函数，80 行仿真统计逐项复现。再次执行全部板端自测均通过，四种被动算法的平均耗时为 14.2–36.5 µs。再次实板点动 ±60 时最小写后余量为 223/199 计数，两次正常停机。最终版反电势算法的末帧估速为 +321/−312 rpm。[最终版串口原文](../../实板记录/observer_final_20261209.txt)
