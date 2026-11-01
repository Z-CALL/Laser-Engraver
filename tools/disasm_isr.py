# -*- coding: utf-8 -*-
"""反汇编 JiGuang.axf 里的 TIM2_IRQHandler，数 working 分支的指令与周期。"""
import sys
from elftools.elf.elffile import ELFFile
from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_MCLASS

AXF = r"C:/Users/27594/Desktop/laser-/03-10.28.22.44/Laser-Engraver/F405RGT6/MDK-ARM/JiGuang/JiGuang.axf"

def dump(path, addr, size, label):
    f = open(path, 'rb')
    elf = ELFFile(f)
    data = None
    for s in elf.iter_sections():
        a = s['sh_addr']; n = s['sh_size']
        if a <= addr < a + n and s['sh_type'] == 'SHT_PROGBITS':
            off = addr - a
            data = s.data()[off:off+size]
            break
    if data is None:
        print("!! 找不到段", hex(addr)); return []
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
    md.detail = False
    out = []
    print("\n===== %s  @%#x  (%d bytes) =====" % (label, addr, size))
    for i in md.disasm(data, addr):
        out.append((i.address, i.mnemonic, i.op_str, i.size))
        print("%08x  %-8s %s" % (i.address, i.mnemonic, i.op_str))
    return out

a = dump(AXF, 0x080048e0, 0x1cc, "TIM2_IRQHandler")
dump(AXF, 0x08001424, 0x10, "HAL_GPIO_ReadPin")
dump(AXF, 0x08001434, 0x14, "HAL_GPIO_TogglePin")
