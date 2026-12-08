# ATK_FOC 项目交接

**已完成 I-F 启动仿真与理想反馈回归。** 默认运行 I-F 模式。下一步是对照实际板卡确定电流采样、PWM 时序和保护接口，准备首次实机拖动。

## 在另一台电脑上继续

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
- 理想反馈模式从 `PMSM_Plant` 取得真实电角度和真实转速。电机按星形对称、表贴式 PMSM 建模，转矩常数暂按 q 轴峰值电流解释。接法和电流口径待实测确认。板卡型号、采样拓扑和 PWM/ADC 时序待确定。[电机资料](电机资料/ATK-BL57H95D20E.heic)

## 下一次工作从这里开始

1. 按过程文档第 2 节复现 I-F 的默认工况、不同初始角、停机再启动和突加负载。当前参数在 0.33 N·m 阶跃下会失步，切勿把该测试点当成已验证的上板能力。
2. 提供 MCU、驱动器及采样电路资料，确认 ADC/PWM 映射、硬件过流关断、快环周期和部署接口，再准备实机空载拖动。
3. 实机基础驱动验证后，再进入观测器的仿真、旁路观察和接管验证。

新电脑上可直接告诉 Codex：

> 先读 HANDOFF.md，复现 I-F 启动和理想反馈基线，沿用现有布局，再根据我的板卡资料对接首次实机拖动。

原电脑用于辅助编辑的三个技能为 `embedded-foc-simulink-codegen`、`simulink-readable-modeling` 和 `simulink-model-auditor`。新电脑如需用 Codex 直接编辑 Simulink，可另外配置 MATLAB 连接器和这些技能。[技能来源](https://github.com/YANG985-CMD/embedded-foc-simulink-codegen)
