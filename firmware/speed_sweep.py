"""从 60 rpm 带电逐档升降，保存故障现场。用法见 README。"""

import argparse
from datetime import datetime
from pathlib import Path
import time

import serial


def sweep(port, peak, log):
    def record(line):
        log.write(f"{datetime.now().isoformat(timespec='milliseconds')} {line}\n")
        log.flush()

    def command(text, ack, expected_rpm=None):
        record(f"> {text}")
        port.write((text + "\n").encode("ascii"))
        acknowledged = False
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            line = port.readline().decode("ascii").strip()
            if not line:
                continue
            record(line)
            if line.startswith("ERR "):
                raise RuntimeError(line)
            if line == ack:
                acknowledged = True
            if line.startswith("ATK_FOC "):
                fields = dict(word.split("=", 1) for word in line.split()[1:])
                if expected_rpm is not None and fields["faults"] != "0":
                    raise RuntimeError(line)
                if acknowledged:
                    if expected_rpm is not None and (
                        fields["drive"] not in ("RUNNING", "ARMING")
                        or fields.get("key_target_rpm") != str(expected_rpm)
                        or fields.get("currents_valid") != "1"
                    ):
                        raise RuntimeError(line)
                    return fields
        raise RuntimeError(f"{text} 回执超时")

    initial = command("STATUS", "OK STATUS")
    if (initial["drive"], initial["faults"], initial.get("currents_valid")) != ("OFF", "0", "1"):
        raise RuntimeError(f"启动前状态不满足条件 {initial}")
    steps = [rpm for rpm in range(60, peak + 1, 60)]
    if peak == 2800:
        steps.append(2800)
    # 先在低速实测减档，再覆盖完整上行与回程。
    profile = ([120, 60] if peak >= 120 else []) + steps[1:] + steps[-2::-1]
    try:
        current = 60
        command("START TEST", "OK START target_rpm=60", current)
        time.sleep(0.5)
        for target in profile:
            command("STATUS", "OK STATUS", current)
            change = "UP" if target > current else "DOWN"
            command(change, f"OK {change} target_rpm={target}", target)
            current = target
            time.sleep(0.25)
        command("STATUS", "OK STATUS", current)
    finally:
        stopped = command("STOP", "OK STOP")
        final = command("STATUS", "OK STATUS")
        if stopped["drive"] != "OFF" or final["drive"] != "OFF":
            raise RuntimeError(f"停机现场 {final}")
    if final["faults"] != "0":
        raise RuntimeError(f"停机时检测到故障 {final}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--baud", type=int, default=1_000_000)
    parser.add_argument("--peak", type=int, choices=[*range(60, 2761, 60), 2800], default=2800)
    args = parser.parse_args()
    directory = Path(__file__).resolve().parent.parent / "实板记录"
    directory.mkdir(exist_ok=True)
    path = directory / f"speed_sweep_{datetime.now():%Y%m%d_%H%M%S_%f}.txt"
    with serial.Serial(args.port, args.baud, timeout=0.25, write_timeout=1) as port:
        if args.baud == 1_000_000:
            port.write(b"SCOPE OFF\n")
        with path.open("x", encoding="utf-8") as log:
            print(f"记录文件 {path}", flush=True)
            sweep(port, args.peak, log)
    print("升降档完成，输出已关闭。")
