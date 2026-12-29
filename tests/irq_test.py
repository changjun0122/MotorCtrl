"""Run linked Thumb code with synthetic timers, GPIO and a first-order motor."""
from pathlib import Path
import struct
import subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

image = Path(__file__).resolve().parents[1] / 'build' / 'MotorCtrl.elf'
symbols = subprocess.check_output(['arm-none-eabi-nm', str(image)], text=True)
sym = {name: int(addr, 16) for addr, _, name in
       (line.split() for line in symbols.splitlines() if len(line.split()) == 3)}
cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
flash, ram, tim2 = 0x08000000, 0x20000000, 0x40000000
tim3, tim4 = tim2 + 0x400, tim2 + 0x800
gpioa, gpiob = 0x40010800, 0x40010c00
end = flash + 0xff00
cpu.mem_map(flash, 65536)
cpu.mem_map(ram, 20480)
cpu.mem_map(tim2, 0x12000)
cpu.mem_write(flash, image.with_suffix('.bin').read_bytes())
cpu.mem_write(sym['_sdata'], bytes(cpu.mem_read(sym['_sidata'], sym['_edata'] - sym['_sdata'])))
cpu.reg_write(UC_ARM_REG_SP, ram + 20480)


def write(addr, value):
    cpu.mem_write(addr, struct.pack('<I', value))


def read(addr):
    return int.from_bytes(cpu.mem_read(addr, 4), 'little')


def call(name):
    cpu.reg_write(UC_ARM_REG_LR, end | 1)
    cpu.emu_start(sym[name] | 1, end, count=10000)
    assert cpu.reg_read(UC_ARM_REG_PC) == end


pins = 0


def bsrr(cpu, access, address, size, value, data):
    global pins
    pins = (pins | (value & 65535)) & ~(value >> 16)


cpu.hook_add(UC_HOOK_MEM_WRITE, bsrr, begin=gpiob + 16, end=gpiob + 16)
assert read(flash + (16 + 28) * 4) == sym['TIM2_IRQHandler'] | 1
for i, base in enumerate([tim2, tim3, tim4], 2):
    write(sym[f'htim{i}'], base)
write(tim2 + 0x0c, 1)  # DIER.UIE
write(tim4 + 0x2c, 3599)
cpu.reg_write(UC_ARM_REG_R0, sym['motor'])
cpu.reg_write(UC_ARM_REG_R1, 65530)
cpu.reg_write(UC_ARM_REG_R2, 0)
call('Motor_Init')

position, rpm, pwm = 65530.0, 0.0, 0
samples = []
for ms in range(1, 14601):
    load = 60 if 5000 < ms <= 10000 else 0
    rpm += (max(0, 800 * pwm / 3600 - load) - rpm) / 150
    if ms <= 14000:
        position += rpm * 80 / 60000
    write(tim3 + 0x24, int(position) & 65535)
    write(gpioa + 8, 0x20 if 50 < ms <= 150 else 0x30)
    write(tim2 + 0x10, 1)  # SR.UIF
    call('SysTick_Handler')
    call('TIM2_IRQHandler')
    assert read(sym['control_cycles']) == ms // 10
    if ms % 10:
        continue
    measured, target, duty, state, count = struct.unpack('<iiiiH', cpu.mem_read(sym['report'], 18))
    pwm = read(tim4 + 0x3c)  # CCR3
    assert count == int(position) & 65535 and target == 200
    assert pwm == duty * 3600 // 1000 and 0 <= pwm <= 2160
    assert pins == (0x21 if pwm else 0)
    if ms < 80:
        assert state == 0 and pwm == 0
    elif ms <= 14000:
        assert state == 1
    samples.append((rpm, pwm))
    if ms in (5000, 10000, 14000):
        avg = sum(r for r, _ in samples[-100:]) / 100
        percent = sum(p for _, p in samples[-100:]) / 3600
        print(f'{ms} ms: {avg:.2f} RPM, {percent:.2f}% PWM')
        assert abs(avg - 200) < 3
        assert abs(percent - (32.5 if load else 25)) < 1
for start, finish in [(500, 1000), (1000, 1400)]:
    speeds = [r for r, _ in samples[start:finish]]
    outside = [i for i, r in enumerate(speeds) if abs(r - 200) > 10]
    assert outside and outside[-1] < 150
    print(f'{start * 10} ms: range {min(speeds):.2f}..{max(speeds):.2f} RPM, '
          f'within 5% after {(outside[-1] + 2) * 10} ms')
assert state == 2 and pwm == 0 and pins == 0
print('PASS: encoder loss -> standby')
