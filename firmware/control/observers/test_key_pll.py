"""用本次构建的 Cortex-M4 ELF 驱动平均逆变器和两对极 PMSM。需 unicorn、pyelftools。"""
import math
import struct
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_SP, UC_ARM_REG_R0, UC_ARM_REG_R1,
                              UC_ARM_REG_R2, UC_ARM_REG_C1_C0_2, UC_CPU_ARM_CORTEX_M4)


def run():
    cpu = Uc(UC_ARCH_ARM, UC_MODE_MCLASS | UC_MODE_THUMB)
    cpu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
    for base, size in [(0x08000000, 0x100000), (0x20000000, 0x20000),
                       (0x40000000, 0x20000), (0xe000e000, 0x2000)]:
        cpu.mem_map(base, size)
    cpu.reg_write(UC_ARM_REG_C1_C0_2, 0x00f00000)
    with (Path(__file__).resolve().parents[2] / "build/atk_foc.elf").open("rb") as handle:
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

    call("AtkIfControl_initialize")
    call("key_pll_reset", 1)
    theta = omega = alpha = beta = 0.0
    duty = (0.5,) * 3
    dt = 0.00005
    sample, output = 0x2001d000, 0x2001d100
    closed = False
    peak_current = 0
    for n in range(1, 46001):
        t = n * dt
        target = 60 if t < 0.3 else 600 if t < 1.05 else 720 if t < 1.65 else 420
        cpu.mem_write(symbols["target_rpm"], struct.pack("<f", target))
        # 上一 PWM 区间平均电压。机械负载为粘性阻尼，接管后额外施加 0.01 N·m。
        va = 23 * (2*duty[0] - duty[1] - duty[2]) / 3
        vb = 23 * (duty[1] - duty[2]) / math.sqrt(3)
        alpha += dt * (va - .2*alpha + 2*omega*.021*math.sin(theta)) / .0004
        beta += dt * (vb - .2*beta - 2*omega*.021*math.cos(theta)) / .0004
        torque = .063 * (-alpha*math.sin(theta) + beta*math.cos(theta))
        omega += dt * (torque - .0002*omega - (.01 if t > .85 else 0)) / .000021
        theta = (theta + dt*2*omega) % (2*math.pi)
        currents = (alpha, (-alpha+math.sqrt(3)*beta)/2, (-alpha-math.sqrt(3)*beta)/2)
        peak_current = max(peak_current, *map(abs, currents))
        cpu.mem_write(sample, struct.pack("<II7fHBB", n, int(t*1000), *currents, 0, 0, 0, 23, 1500, 7, 1))
        assert call("key_step", sample, n % 5 == 0, output), f"控制器关断于 {t:.5f} s"
        duty = struct.unpack("<3f", cpu.mem_read(output, 12))
        cpu.mem_write(0x40010034, struct.pack("<3I", *(round(d*2100) for d in duty)))
        call("key_pll_collect", sample, n, 300)
        if n > 1 and n % 5 == 1:
            call("key_pll_process")
        y = struct.unpack("<9f", cpu.mem_read(symbols["AtkIfControl_Y"], 36))
        if y[7] == 5 and not closed:
            print(f"接管 {t:.3f} s", flush=True)
        closed |= y[7] == 5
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
    assert closed and peak_current < 6


if __name__ == "__main__":
    run()
