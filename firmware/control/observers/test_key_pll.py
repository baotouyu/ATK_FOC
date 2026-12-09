"""用本次构建的 Cortex-M4 ELF 驱动平均逆变器和两对极 PMSM。需 unicorn、pyelftools。"""
import math
import argparse
import csv
import statistics
import struct
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_SP, UC_ARM_REG_R0, UC_ARM_REG_R1,
                              UC_ARM_REG_R2, UC_ARM_REG_C1_C0_2, UC_CPU_ARM_CORTEX_M4)


def load_firmware(elf_path):
    cpu = Uc(UC_ARCH_ARM, UC_MODE_MCLASS | UC_MODE_THUMB)
    cpu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
    for base, size in [(0x08000000, 0x100000), (0x20000000, 0x20000),
                       (0x40000000, 0x20000), (0xe000e000, 0x2000)]:
        cpu.mem_map(base, size)
    cpu.reg_write(UC_ARM_REG_C1_C0_2, 0x00f00000)
    with elf_path.open("rb") as handle:
        elf = ELFFile(handle)
        symbols = {s.name: s["st_value"] for s in elf.get_section_by_name(".symtab").iter_symbols()}
        for seg in elf.iter_segments():
            if seg["p_type"] == "PT_LOAD" and seg["p_filesz"]:
                cpu.mem_write(seg["p_vaddr"], seg.data())
    stop = 0x080ff000
    cpu.reg_write(UC_ARM_REG_SP, 0x20020000)

    def call(name, *args):
        for register, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2), args):
            cpu.reg_write(register, value)
        cpu.reg_write(UC_ARM_REG_LR, stop | 1)
        cpu.emu_start(symbols[name] | 1, stop, count=50000)
        return cpu.reg_read(UC_ARM_REG_R0)

    return cpu,symbols,call


def replay(elf_path,path,direction):
    cpu,_,call=load_firmware(elf_path)
    with path.open(encoding="utf-8-sig") as handle:
        records=list(csv.DictReader(handle))
    state,buf=0x2001d000,0x2001d100
    call("selected_reset")
    speeds=[]
    for offset in range(0,len(records)-5,5):
        block=bytearray()
        for row in records[offset:offset+6]:
            block.extend(struct.pack("<5hH",*(int(row[key]) for key in
                ("iu_ma","iv_ma","iw_ma","ccr_u_minus_v","ccr_w_minus_v","bus_mv"))))
        cpu.mem_write(buf,bytes(block))
        call("selected_step",state,buf,direction & 0xffffffff)
        omega=struct.unpack("<5f",cpu.mem_read(state,20))[3]
        speeds.append(omega*15/math.pi)
    stable=speeds[-400:]
    print(f"回放 {direction*600:+} rpm 末100ms 均值={statistics.mean(stable):.2f} 标准差={statistics.pstdev(stable):.2f}")
    assert abs(statistics.mean(stable)-direction*600)<75


def run(elf_path,salient=False):
    cpu,symbols,call=load_firmware(elf_path)
    call("AtkIfControl_initialize")
    call("key_pll_reset", 1)
    theta = omega = alpha = beta = 0.0
    duty = (0.5,) * 3
    dt = 0.00005
    sample, output = 0x2001d000, 0x2001d100
    closed = False
    peak_current = 0
    saw_hfi=False
    errors=[]
    low_speed_errors=[]
    for n in range(1, 46001):
        t = n * dt
        target = 60 if t < (0.75 if salient else .3) else 600 if t < 1.3 else 720 if t < 1.65 else 420
        cpu.mem_write(symbols["target_rpm"], struct.pack("<f", target))
        # 上一 PWM 区间平均电压。机械负载为粘性阻尼，接管后额外施加 0.01 N·m。
        va = 23 * (2*duty[0] - duty[1] - duty[2]) / 3
        vb = 23 * (duty[1] - duty[2]) / math.sqrt(3)
        cos_t,sin_t=math.cos(theta),math.sin(theta)
        if salient:
            ld,lq=.0004,.0006
            id_=alpha*cos_t+beta*sin_t
            iq=beta*cos_t-alpha*sin_t
            id_+=dt*(va*cos_t+vb*sin_t-.2*id_+2*omega*lq*iq)/ld
            iq+=dt*(vb*cos_t-va*sin_t-.2*iq-2*omega*(ld*(alpha*cos_t+beta*sin_t)+.021))/lq
            next_angle=theta+dt*2*omega
            alpha=id_*math.cos(next_angle)-iq*math.sin(next_angle)
            beta=id_*math.sin(next_angle)+iq*math.cos(next_angle)
            torque=3*(.021+(ld-lq)*id_)*iq
        else:
            alpha += dt * (va - .2*alpha + 2*omega*.021*sin_t) / .0004
            beta += dt * (vb - .2*beta - 2*omega*.021*cos_t) / .0004
            torque = .063 * (-alpha*sin_t + beta*cos_t)
        omega += dt * (torque - .0002*omega - (.01 if t > .85 else 0)) / .000021
        theta = (theta + dt*2*omega) % (2*math.pi)
        currents = (alpha, (-alpha+math.sqrt(3)*beta)/2, (-alpha-math.sqrt(3)*beta)/2)
        peak_current = max(peak_current, *map(abs, currents))
        cpu.mem_write(sample, struct.pack("<II7fHBB", n, int(t*1000), *currents, 0, 0, 0, 23, 1500, 7, 1))
        if not call("key_step", sample, n % 5 == 0, output):
            values=struct.unpack("<3I2f2If2I4f",cpu.mem_read(symbols["stats"],56))
            raise AssertionError(f"控制器关断于 {t:.5f} s，观测状态={values}，模型轴速={omega*30/math.pi:.1f} rpm")
        duty = struct.unpack("<3f", cpu.mem_read(output, 12))
        cpu.mem_write(0x40010034, struct.pack("<3I", *(round(d*2100) for d in duty)))
        call("key_pll_collect", sample, n, 300)
        if n > 1 and n % 5 == 1:
            call("key_pll_process")
        y = struct.unpack("<9f", cpu.mem_read(symbols["AtkIfControl_Y"], 36))
        if y[7] == 5 and not closed:
            print(f"接管 {t:.3f} s", flush=True)
        closed |= y[7] == 5
        if y[7]==6 and not saw_hfi:
            print(f"HFI 低速接管 {t:.3f} s")
        saw_hfi |= y[7]==6
        if salient and n in (10000,14000):
            assert y[7]==6, "凸极模型应在 60 rpm 保持 HFI 接管"
        if y[7]==6 and n%5==1:
            estimated=struct.unpack("<f",cpu.mem_read(symbols["stats"]+16,4))[0]
            low_speed_errors.append(math.degrees(math.remainder(estimated-theta,2*math.pi)))
        if y[7]==5 and n%5==1:
            estimated=struct.unpack("<5f",cpu.mem_read(symbols["pll"],20))[2]
            errors.append(math.degrees(math.remainder(estimated-theta,2*math.pi)))
        if n in (5000, 20000, 32000, 45000):
            rpm = omega * 30 / math.pi
            print(f"t={t:.3f} 给定={target} 模型转速={rpm:.1f} 阶段={y[7]:.0f}", flush=True)
            if n in (20000, 32000):
                assert y[7] == 5 and abs(rpm-target) < 35
                # 反馈过期时，快环必须拒绝输出。
                assert call("key_pll_angle", n + 20, output) == 0xffffffff
            else:
                assert y[7] != 5
    print(f"电流峰值 {peak_current:.3f} A")
    rms=math.sqrt(statistics.mean(e*e for e in errors))
    print(f"中速接管期间相对模型转子真值 RMS={rms:.2f} 电角度°")
    if salient:
        axis_rms=math.sqrt(statistics.mean(e*e for e in low_speed_errors))
        print(f"HFI 低速相对模型有极性转子角 RMS={axis_rms:.2f} 电角度°")
        assert axis_rms<20
    assert closed and peak_current < 6 and rms<30 and saw_hfi==salient


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--elf", type=Path, default=Path(__file__).resolve().parents[2] / "build/atk_foc.elf")
    parser.add_argument("--salient",action="store_true",help="HFI 专用，验证 Lq=0.6mH 的低速接管")
    parser.add_argument("--replay",type=Path,help="带电实板原始采样 CSV")
    parser.add_argument("--direction",type=int,choices=[1,-1],default=1)
    args=parser.parse_args()
    if args.replay:
        replay(args.elf,args.replay,args.direction)
    else:
        run(args.elf,args.salient)
