"""通过已打开的 FluxScope 配置实板、读取采集缓存或回放现有记录。只依赖 Python 标准库。"""
import argparse
import csv
import json
import os
import re
import sys
import time
from datetime import datetime
from pathlib import Path
from urllib.request import Request, urlopen

from profiles import BAUD, LAYOUTS, install_profile

MODES = {"wave": "WAVE", "live": "ON", "current": "CURRENT"}


def call(tool, **args):
    request = {"jsonrpc": "2.0", "id": 1, "method": "tools/call",
               "params": {"name": "foc_" + tool, "arguments": args}}
    with urlopen(Request("http://127.0.0.1:18580/mcp", json.dumps(request).encode(),
                         {"Content-Type": "application/json"}), timeout=15) as response:
        reply = json.load(response)
    if "error" in reply:
        raise ValueError(reply["error"])
    result = reply["result"]
    message = result["content"][0]["text"]
    if result.get("isError"):
        raise ValueError(message)
    return json.loads(message)


def serial(action, **kwargs):
    return call("stream_and_serial_control", action=action, **kwargs)


def select_profile(kind, port):
    name = install_profile(kind, port)
    call("save_or_load_profile", action="load", profile_name=name)
    if call("get_status", console_tail=1)["profile_name"] != name:
        raise ValueError("FluxScope 未能载入 " + name)


def connect(port):
    status = call("get_status", console_tail=1)
    if status["is_streaming"] and f"{port} @ {BAUD} (FireWater)" in status["source"]:
        return
    result = serial("connect_serial", port=port, baudrate=BAUD, protocol="firewater",
                    data_bits=8, stop_bits=1, parity="none", flow_control="none")
    if result.get("status") != "connected":
        raise ValueError(result)


def command(text):
    if serial("send_command", command=text + "\n").get("status") != "sent":
        raise ValueError("FluxScope 未发送 " + text)


def command_output(text, timeout, tail):
    # 接收线程可能先于串口发送线程写入回执，以发送前的终端快照为界。
    def recent():
        return call("get_status", console_tail=tail)["recent_console_lines"]

    previous = recent()
    command(text)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        lines = recent()
        overlap = min(len(previous), len(lines))
        while overlap and previous[-overlap:] != lines[:overlap]:
            overlap -= 1
        yield from lines[overlap:]
        previous = lines
        time.sleep(0.10)


def scope_mode(mode):
    text = "SCOPE " + mode
    for line in command_output(text, 3, 20):
        if line.startswith("OK " + text):
            return
    raise ValueError("固件未确认 " + text)


def live(kind, port):
    connect(port)
    scope_mode("OFF")
    select_profile(kind, port)
    serial("clear_buffer")
    serial("resume")
    scope_mode(MODES[kind])
    time.sleep(0.35)
    status = call("get_status", console_tail=1)
    if not status["buffered_frames"]:
        raise ValueError("FluxScope 尚未收到 FireWater 数值帧")
    call("navigate_and_view", page="scope", scope_view={"follow_enabled": True})
    print(f"{status['profile_name']} · {status['source']} · 已收到 {status['buffered_frames']} 帧")


def receive_rows(kind):
    text = "TRACE" if kind == "trace" else "OBS DATA"
    prefix = kind.upper() + "_ROW "
    end = "END " + text
    count = None
    rows = {}
    for line in command_output(text, 90, 500):
        if line.startswith("ERR "):
            raise ValueError(line)
        if line.startswith(("TRACE rows=", "OBS DATA rpm=")):
            field = "coast_rows" if kind == "coast" else "rows"
            count = int(re.search(rf"\b{field}=(\d+)", line)[1])
        if line.startswith(prefix):
            row = list(map(int, line[len(prefix):].split(",")))
            rows[row[0]] = row
        if line == end:
            if not count or len(rows) != count:
                raise ValueError(f"板上声明 {count} 行，实际收到 {len(rows)} 行")
            return list(rows.values())
    raise ValueError("等待板上采集数据超时")


def headers(kind):
    return [field[0] for field in LAYOUTS[kind][1]]


def open_wave(kind, rows, path, port):
    if not rows:
        raise ValueError("波形为空")
    fields = headers(kind)
    first = rows[0][0]
    output = []
    previous = -1
    for row in rows:
        if len(row) != len(fields):
            raise ValueError("CSV 通道数不符")
        ticks = (row[0] - first) % (1 << 32) if kind == "coast" else row[0]
        if ticks <= previous:
            raise ValueError("板上时间或序号未递增")
        previous = ticks
        seconds = ticks * (0.000001 if kind == "trace" else 0.000050)
        output.append((f"{seconds:.6f}", *row))
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        writer.writerow(["time_s", *fields])
        writer.writerows(output)
    select_profile(kind, port)
    serial("load_csv", csv_path=str(path.resolve()), adopt_csv_headers=False)
    status = call("get_status", console_tail=1)
    if status["buffered_frames"] != len(rows):
        raise ValueError(f"FluxScope 回读 {status['buffered_frames']} 帧，期望 {len(rows)} 帧")
    call("navigate_and_view", page="scope", scope_view={"fit_all": True, "follow_enabled": False})
    print(f"{status['profile_name']} · {len(rows)} 帧 · {output[-1][0]} s · {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM4")
    actions = parser.add_subparsers(dest="action", required=True)
    actions.add_parser("wave", help="三相电流和转速 2000 Hz 全速显示")
    actions.add_parser("live", help="27 通道 500 Hz 实时调试")
    actions.add_parser("current", help="三相电流 4000 Hz 快显")
    actions.add_parser("open", help="打开已有 ATK 原始 CSV").add_argument("csv", type=Path)
    capture = actions.add_parser("capture", help="停机后读取板上最新一次采集到 FluxScope")
    capture.add_argument("kind", choices=["trace", "drive", "coast"])
    args = parser.parse_args()
    if args.action in MODES:
        live(args.action, args.port)
        return
    if args.action == "open":
        with args.csv.open(encoding="utf-8-sig", newline="") as handle:
            reader = csv.reader(handle)
            header = next(reader, [])
            kind = next((k for k in ("trace", "drive", "coast") if header == headers(k)), None)
            if not kind:
                raise ValueError("未识别的 ATK 原始 CSV 表头")
            rows = [list(map(int, row)) for row in reader if row]
        stem = args.csv.stem
    else:
        kind = args.kind
        connect(args.port)
        active = call("get_status", console_tail=1)["profile_name"]
        active_kind = next((k for k in MODES if active == "ATK_F407_" + LAYOUTS[k][0]), None)
        if active_kind is None:
            active_kind = "wave"
            select_profile(active_kind, args.port)
        scope_mode(MODES[active_kind])
        rows = receive_rows(kind)
        scope_mode("OFF")
        stem = kind
    directory = Path(os.environ["LOCALAPPDATA"]) / "ATK_FOC" / "FluxScope"
    directory.mkdir(parents=True, exist_ok=True)
    output = directory / f"{stem}_{datetime.now():%Y%m%d_%H%M%S_%f}.csv"
    open_wave(kind, rows, output, args.port)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError) as exc:
        sys.exit(f"FluxScope 调试失败：{exc}")
