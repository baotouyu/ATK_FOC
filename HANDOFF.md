# ATK_FOC 项目交接

**截至 2026-12-08，已验证理想转子反馈下的 FOC 双闭环。下一项任务是在仿真中加入 I-F 启动，让控制器自己产生电角度，再用电机模型的真实转速判断转子是否跟上。** 实机拖动、观测器并行估算和无感接管留待后续阶段。

## 在另一台电脑上继续

1. 使用有权访问私有仓库的 GitHub 账号。首次下载运行 `gh repo clone baotouyu/ATK_FOC`。已有本地副本时，在仓库根目录运行 `git status -sb`，确认当前在 `main` 并处理本地改动后，用 `git pull --ff-only` 同步。
2. 已验证的环境为 MATLAB/Simulink R2025b。在 MATLAB 中将当前目录设为克隆后的仓库根目录，执行下面三行。模型与同名数据字典都在 `模型` 目录，无需准备工作区变量。

   ```matlab
   cd('模型')
   open_system('PMSM_FOC_Bench','window')
   out = sim(Simulink.SimulationInput('PMSM_FOC_Bench'));
   ```

3. 打开 `Waveforms_and_Logs/Speed_rpm` 查看速度，打开 `Waveforms_and_Logs/DQ_Currents_A` 查看电流。核对下表后再开始改模型。[默认波形](仿真结果/closed-loop.png) · [复现代码和指标计算](文档/从闭环仿真到无感FOC的开发与验证.md)

| 默认工况 | 已验证的结果 |
| --- | --- |
| 0.02 s 从静止给定 1200 rpm | 启动峰值 1235.41 rpm |
| 0.35 s 突加 0.33 N·m 负载 | 最低 1026.23 rpm，13.45 ms 后回到并保持在目标 ±1% |
| 0.70 s 仿真结束 | 转速 1200.00 rpm，q 轴电流 5.278 A |

## 已做的设计决定

- 工程采用双文件。控制结构在 SLX，电机参数、PI 增益和默认工况在同名 SLDD。电机为 ATK-BL57H95D20E，24 V、2 对极。当前电流环周期 50 µs，速度环周期 250 µs。[模型](模型/PMSM_FOC_Bench.slx) · [数据字典](模型/PMSM_FOC_Bench.sldd)
- 用户认可当前画法。顶层从左向右依次为 `FOC_Controller`、`Average_Inverter` 和 `PMSM_Plant`。长反馈线使用带物理量和单位的本地标签，波形与记录集中在下方。布局整理前后，速度、dq 电流和占空比的 14,001 个采样点逐点一致。[顶层总览](仿真结果/model-overview.png)
- 现有控制器从 `PMSM_Plant` 取得真实电角度和真实转速。电机按星形对称、表贴式 PMSM 建模，转矩常数暂按 q 轴峰值电流解释。接法和电流口径待实测确认。板卡型号、采样拓扑和 PWM/ADC 时序待确定。[电机资料](电机资料/ATK-BL57H95D20E.heic)

## 下一次工作从这里开始

1. 在 `FOC_Controller` 中增加可选择的 I-F 模式，保留当前理想反馈模式，用相同工况回归比较。
2. 让 `Clarke_Park` 和 `Inverse_Park_SVPWM` 共用积分生成的启动角。旁路 `Speed_PI`，由启动状态机给限幅的电流参考；补上定位所需的 d 轴给定。同时检查 `DQ_Current_PI` 中使用真实转速的解耦和反电势前馈支路。
3. 仿真验证定位、升频、保持和停机再启动。同步记录给定电角度、电机真实电角度、实际转速、dq 电流和占空比。改变初始角与负载，检查实际转速是否跟随、角差是否持续漂移。记录可复现的电流和升频斜率。
4. I-F 仿真通过后再做实机拖动；随后让观测器并行估算，验证后再切换角度和速度反馈。各阶段操作、观测量和验收依据见[开发与验证过程文档](文档/从闭环仿真到无感FOC的开发与验证.md)。

新电脑上的 Codex 可直接从这句话接手：

> 先读仓库根目录的 HANDOFF.md，复现默认基线，再按过程文档第 2 节实现并验证 I-F 启动仿真。保留理想反馈对照模式，沿用现有模型布局，给我看转子有没有跟上。

原电脑用于辅助编辑的三个技能为 `embedded-foc-simulink-codegen`、`simulink-readable-modeling` 和 `simulink-model-auditor`。新电脑如需用 Codex 直接编辑 Simulink，可另外配置 MATLAB 连接器和这些技能。[技能来源](https://github.com/YANG985-CMD/embedded-foc-simulink-codegen)
