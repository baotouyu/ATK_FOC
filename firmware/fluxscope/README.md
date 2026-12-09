# 在 FluxScope 看 ATK 电机实板波形

打开 FluxScope 2.0，在 `firmware` 目录运行 `.\fluxscope.cmd`。默认使用 COM4、115200、8N1 和 VOFA+ FireWater。脚本通过本机 FluxScope 的 MCP 服务配置当前窗口，串口始终由 FluxScope 打开。换串口可用 `.\fluxscope.cmd --port COM5 live`。脚本优先使用烧录工具自带的 Python，也支持 PATH 中的 Python 3.8 及以上版本。[FluxScope 项目与协议说明](https://github.com/ChengJiaAI/FluxScope)

| 想做什么 | 操作 |
| --- | --- |
| 看按键启动、母线、dq 电流、磁场转速和故障 | 运行 `.\fluxscope.cmd live`。打开 27 通道预设，目标更新率 50 Hz。 |
| 看运转时三相电流的形状 | 运行 `.\fluxscope.cmd current`。打开 3 通道预设，目标更新率 500 Hz。 |
| 读取驱动和首次故障现场 | FluxScope **终端**发送 `status`。回执含 TIM1/ADC 时序和锁存的故障详情。 |
| 点动、连续启动及调速 | 终端发送 `jog 60` 或 `jog -60` 点动 500 ms。`start`、`up`、`down`、`stop` 对应启动、加速、减速和停止。`start test` 有 60 s 时限。 |
| 做输出关断的时序测试或清除锁存 | 终端发送 `timing 1` 或 `clear`。短形式点动和计时使用 21–25 V、6 A、45 °C 限值。原五参数格式可继续使用。 |
| 回放最近一次点动启动过程 | 点动结束后运行 `.\fluxscope.cmd capture trace`。保留原始时间戳，含启动阶段、角度、三相和 dq 电流、母线及 CCR 写后余量。 |
| 回放观测器实板采集 | 在终端发送 `obs jog 600`。点动和滑行采集结束后，分别用 `.\fluxscope.cmd capture drive` 和 `.\fluxscope.cmd capture coast` 打开。驱动段按 50 µs 一帧，滑行段按原始 ADC 序号换算时间。 |
| 调试观测器算法 | 终端支持 `obs test 1` 至 `obs test 5`、`obs run 1` 至 `obs run 4` 和 `obs live`。捕获指令支持 ±60、±600 rpm，滑行电压记录来自 ±600 rpm 工况。 |
| 打开仓库里的旧波形 | 例如 `.\fluxscope.cmd open ..\实板记录\observer_mid_+600_drive.csv`，可识别启动、驱动或滑行三种表头。 |

回放会把示波器的数据源切到文件。运行 `.\fluxscope.cmd live` 或 `.\fluxscope.cmd current` 回到实板。每次导出带 `time_s` 的完整 CSV 存在 `%LOCALAPPDATA%\ATK_FOC\FluxScope`，程序会核对板上声明的行数及软件载入的帧数。

### 数据口径

- 第一张图的 U、V、W 是绕组相电流，单位 mA。三相端电压通道来自板上对母线负端的滤波采样。按键或 `start` 运行时，PLL 每秒估算 4000 次。速度图同时显示目标、斜坡和估速，控制阶段 5 表示 PLL 正在校正实际控制角。`obs jog` 仍使用独立的限时采集窗口。停机后 PLL 读数保留最近值。
- 常规帧含三相电流、驱动状态、故障、母线、板温、电流有效标志、目标及斜坡转速、指令电角度、启动阶段、dq 给定或反馈、三路指令占空比、三相滤波电压、采样掩码和五路 PLL 诊断。板温单位为 0.01 °C，值 −32768 表示无有效温度。当前模型的 q 轴给定固定为零，启动回放中有对应列。[完整列序与单位](profiles.py)
- 上电默认发送原文本诊断。终端发送 `scope on`、`scope current`、`scope off` 可切换发送格式；使用对应的启动脚本会同时切换软件通道布局。FireWater 每行是一帧 ASCII 十进制数，逗号分列，以 CRLF 结束。普通命令回执、首次故障现场以及带行标的 RAM 导出通过同一终端接收。直接使用旧采集脚本前发送 `scope off` 并断开 FluxScope 串口。
- 快环和 ADC 仍按 20 kHz 工作。实时显示使用前台抽样及 DMA，串口忙时跳过波形帧，命令回执优先。精确比较启动瞬态、相位或做频谱分析可读取板上 RAM 数据。实时模式的横轴取自上位机收包，RAM 回放的横轴取自板上采样。
- AI 可通过 `foc_get_status` 读状态和终端、`foc_query_waveform` 读各通道数值或实验切片、`foc_compute_fft` 分析波形。通过 `foc_stream_and_serial_control/send_command` 手动发送指令时需附 LF，如 JSON 字符串 `"STATUS\n"`。软件终端输入框会自动加 LF。

### 2026-12-09 实板验收

| 试验 | FluxScope 与实板回读 |
| --- | --- |
| 27 通道模式，`jog 60` | 收到运行帧，磁场给定 60 rpm，d 轴给定 4500 mA、反馈 4514 mA。到时关断，9989 次 CCR 提交，最小写后余量 245 tick，首次时序故障编号 0。 |
| 三相快显，`jog -60` | 运行、状态查询窗口软件估计 475 帧/s，U 相峰峰值 9320 mA。9983 次 CCR 提交，最小余量 203 tick，关断后故障为零。 |
| `obs jog 600` | 900 ms 后关断，故障为零。4 kHz 旁路 PLL 更新 819 次，超期 0 次，最近估速 596.805 rpm。驱动段 4096 帧，滑行段 160 帧，均通过软件回读核对。 |
| 时间轴 | 启动回放 975 帧，最后时刻 0.499000 s。600 rpm 驱动段 0.204750 s，滑行段 0.159000 s。 |

本机「分析」页已保存实验 **ATK +600 rpm 三相电流实测**。实板镜像 HEX 文件的 SHA-256 为 `5d0d8da213d7b3c38d5f3962531d6a092b779285cb5b8a7c8891ce92008a8752`。[600 rpm 实板波形截图](../../实板记录/FluxScope_600rpm_实板波形.png)
