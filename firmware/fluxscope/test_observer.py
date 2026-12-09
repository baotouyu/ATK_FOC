"""通过 FluxScope 运行当前烧录方案的空载阶梯试验，输出串口原文。"""
import argparse
import re
import time
from atk_scope import command_output, connect


def read(text, prefix, seconds=2):
    acknowledged = text != "STATUS"
    for line in command_output(text, seconds, 50):
        if line.startswith(("TIMING ", "FIRST ", "ATK_FOC ", "OK ", "ERR ", "OBS ")):
            print(line, flush=True)
        if line.startswith("ERR "):
            raise RuntimeError(line)
        if line.startswith("OK STATUS"):
            acknowledged=True
        if acknowledged and line.startswith(prefix):
            return line
    raise RuntimeError(f"{text} 超时，等待 {prefix}")


def check_state(expected, require_clean=True):
    line = read("STATUS", "ATK_FOC ")
    if f"drive={expected} " not in line or (require_clean and not re.search(r"\bfaults=0\b",line)):
        raise RuntimeError(line)


def sample(variant, target):
    time.sleep(.5)
    line = read("OBS LIVE", "OBS LIVE ")
    data = dict(re.findall(r"(\w+)=([\w-]+)",line))
    if data["observer"] != variant or int(data["late"]):
        raise RuntimeError(line)
    if target >= 600:
        expected = "EMF_PLL" if variant == "HFI" else variant
        if data["mode"]!="2" or data["source"] != expected or abs(int(data["rpm_milli"])/1000-target)>max(85,target*.12):
            raise RuntimeError(f"{target} rpm 接管检查失败 {line}")
    elif data["source"] not in ({"IF","HFI"} if variant=="HFI" and target<=150 else {"IF"}):
        raise RuntimeError(f"{target} rpm 低速来源异常 {line}")
    check_state("RUNNING")


def run(variant, port, maximum):
    connect(port)
    read("STOP", "OK STOP")
    check_state("OFF")
    read("OBS CONFIG", "OBS CONFIG observer="+variant)
    try:
        read("START TEST", "OK START target_rpm=60")
        target = 60
        for stop in (60, 120, 600, 720, 1200, 1800, 2340, 2800, 420):
            if stop > maximum:
                continue
            while target != stop:
                up = stop > target
                target = min(2800,target+60) if up else ((target-1)//60)*60
                cmd = "UP" if up else "DOWN"
                read(cmd, f"OK {cmd} target_rpm={target}")
            sample(variant, target)
            if variant=="HFI" and target in (60,120):
                for _ in range(3):
                    sample(variant,target)
    finally:
        read("STOP", "OK STOP")
        check_state("OFF",require_clean=False)
    check_state("OFF")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("variant", choices=["EMF_PLL","SMO","FLUX","EKF","HFI"])
    parser.add_argument("--port", default="COM4")
    parser.add_argument("--maximum", type=int, choices=[720,1200,1800,2340,2800],default=2800)
    args=parser.parse_args()
    run(args.variant,args.port,args.maximum)
