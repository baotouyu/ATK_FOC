"""ATK 固件的 FireWater 列序、单位及 FluxScope 分屏预设。"""
import json
import os
from pathlib import Path

BAUD = 1_000_000

# 每项依次为固件字段、图例、单位、所属图。空图表示默认只在通道列表读取。
LIVE = [
    ("iu_mA", "U 相电流", "mA", "abc"), ("iv_mA", "V 相电流", "mA", "abc"),
    ("iw_mA", "W 相电流", "mA", "abc"), ("state", "驱动状态", "", ""),
    ("faults", "故障位", "", ""), ("bus_mV", "母线电压", "mV", "bus"),
    ("board_cC", "板温", "0.01 °C", ""), ("valid", "相电流有效", "", ""),
    ("target_rpm", "目标磁场转速", "rpm", "speed"), ("field_rpm", "斜坡磁场转速", "rpm", "speed"),
    ("angle_mrad", "电流矢量控制角", "mrad", ""), ("stage", "控制阶段（5 为 PLL 接管）", "", ""),
    ("id_ref_mA", "d 轴给定", "mA", "dq"), ("id_mA", "d 轴反馈", "mA", "dq"),
    ("iq_mA", "q 轴反馈", "mA", "dq"), ("duty_u", "U 指令占空比", "‰", ""),
    ("duty_v", "V 指令占空比", "‰", ""), ("duty_w", "W 指令占空比", "‰", ""),
    ("u_mv", "U 对母线负端滤波电压", "mV", "bus"), ("v_mv", "V 对母线负端滤波电压", "mV", "bus"),
    ("w_mv", "W 对母线负端滤波电压", "mV", "bus"), ("measured_mask", "直接采样掩码", "", ""),
    ("pll_updates", "PLL 累计更新", "次", ""), ("pll_rpm", "PLL 估算转速", "rpm", "speed"),
    ("pll_mrad", "PLL 最近电角度", "mrad", ""), ("pll_late", "PLL 累计超期", "次", ""),
    ("pll_ticks", "PLL 最大延迟", "tick", ""),
]
TRACE = [
    ("time_us", "板上时间", "µs", ""), ("sequence", "ADC 帧号", "", ""),
    LIVE[11], ("field_mrpm", "斜坡磁场转速", "0.001 rpm", "speed"),
    ("angle_urad", "指令电角度", "µrad", ""), LIVE[5], LIVE[21], *LIVE[:3], *LIVE[12:14],
    ("iq_ref_mA", "q 轴给定", "mA", "dq"), LIVE[14], ("ccr_ticks", "CCR 写后余量", "tick", ""),
]
DRIVE = [
    ("sample", "采样序号", "", ""), *[(k.lower(), n, u, g) for k, n, u, g in LIVE[:3]],
    ("ccr_u_minus_v", "CCR U−V", "tick", "ccr"), ("ccr_w_minus_v", "CCR W−V", "tick", "ccr"),
    ("bus_mv", "母线电压", "mV", ""),
]
COAST = [TRACE[1], *[(k, n, u, "volt") for k, n, u, _ in LIVE[18:21]]]
WAVE = [*LIVE[:5], LIVE[7], LIVE[8], LIVE[11], LIVE[23],
        ("adc_seq", "ADC 采样序号（低 16 位）", "", "")]
LAYOUTS = {
    "wave": ("全速波形", WAVE, 2000),
    "live": ("实时调试", LIVE, 500), "current": ("三相电流", LIVE[:3], 4000),
    "trace": ("启动回放", TRACE, 1000), "drive": ("观测器驱动段", DRIVE, 20000),
    "coast": ("滑行电压", COAST, 1000),
}
PLOTS = {"abc": "三相绕组电流", "dq": "dq 电流", "speed": "磁场转速",
         "ccr": "相间比较值", "volt": "滑行端电压", "bus": "母线与相端滤波电压"}
COLORS = ["#0284C7", "#EA580C", "#16A34A", "#9333EA"]
STATES = {str(i): {"label": n} for i, n in enumerate(["关断", "使能准备", "运行", "禁止功率输出计时"])}
FAULTS = dict(enumerate(["时钟", "硬件刹车", "采样", "母线电压", "相电流", "PWM 时序", "控制指令", "板温"]))


def install_profile(kind, port):
    title, fields, rate = LAYOUTS[kind]
    name = "ATK_F407_" + title
    channels = []
    plots = {}
    for i, (key, label, unit, group) in enumerate(fields):
        channel = dict(index=i, name=label, alias=key, unit=unit, visible=bool(group),
                       color=COLORS[i % len(COLORS)], plot_id=group or "none", decimals=0)
        if group:
            plots[group] = dict(id=group, title=PLOTS[group], y_label=unit)
        channels.append(channel)
    has_status = kind in ("wave", "live")
    decode = dict(initialized=True, enabled=has_status, isr_enabled=False,
                  state_enabled=has_status, fault_enabled=has_status)
    if has_status:
        decode.update(state_channel=3, state_enum_map=STATES, fault_channel=4, fault_map=FAULTS)
        channels[3].update(decoder_type="enum", enum_map=STATES)
        channels[4].update(decoder_type="bitmask", bitmask_map=FAULTS)
    cards = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 23] if kind == "live" else list(range(min(8, len(fields))))
    if kind == "wave":
        cards = list(range(len(WAVE)-1))
    widgets = [dict(id="atk_values", type="num_grid", title="实时读数", enabled=True, cols=2,
                    cards=[dict(ch=f"CH{i}", dec=0, sub="none", rules=[]) for i in cards]),
               dict(id="atk_curves", type="quick_visibility", title="显示通道", enabled=True, cols=1)]
    profile = dict(profile_name=name, channels=channels, plots=list(plots.values()), math_channels=[],
                   connection=dict(last_port=port, baudrate=BAUD, protocol="firewater"),
                   nominal_sample_hz=rate, baudrate=BAUD, status_decode=decode, theme="light",
                   follow_span_sec=0.35 if kind in ("current", "wave") else 2, widgets_initialized=True,
                   drawer_widgets=widgets)
    directory = Path(os.environ["APPDATA"]) / "FluxScope" / "profiles"
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / (name + ".json")
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(profile, ensure_ascii=False, indent=2), encoding="utf-8")
    tmp.replace(path)
    return name
