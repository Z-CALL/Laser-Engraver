# -*- coding: utf-8 -*-
import os, sys

ROOT = r"C:/Users/27594/Desktop/laser-/03-10.28.22.44/Laser-Engraver"
FW = os.path.join(ROOT, "F405RGT6")
QT = os.path.join(ROOT, "Qt")

def lines(p):
    try:
        with open(p, "rb") as f:
            return sum(1 for _ in f)
    except Exception:
        return 0

# 归属: GEN=工具生成, USER=用户原创, AI=AI主导, MIX=(总行, AI行) 混合
SPEC = {
    # ---- 固件 Src ----
    "Core/Src/oled.c":            ("USER", 0),
    "Core/Src/test.c":            ("AI", 0),
    "Core/Src/tf_card.c":         ("AI", 0),
    "Core/Src/tf_fat.c":          ("AI", 0),
    "Core/Src/tf_image.c":        ("AI", 0),
    "Core/Src/system_stm32f4xx.c":("GEN", 0),
    "Core/Src/main.c":            ("MIX", 190),
    "Core/Src/usart.c":           ("USER", 0),
    "Core/Src/stm32f4xx_it.c":    ("MIX", 56),
    "Core/Src/Bluetooth.c":       ("USER", 0),
    "Core/Src/tim.c":             ("USER", 0),
    "Core/Src/limit.c":           ("USER", 0),
    "Core/Src/sdio.c":            ("GEN", 0),
    "Core/Src/bsp_delay.c":       ("USER", 0),
    "Core/Src/adc.c":             ("GEN", 0),
    "Core/Src/spi.c":             ("GEN", 0),
    "Core/Src/usb_otg.c":         ("GEN", 0),
    "Core/Src/i2c.c":             ("GEN", 0),
    "Core/Src/gpio.c":            ("GEN", 0),
    "Core/Src/stm32f4xx_hal_msp.c":("GEN", 0),
    "Core/Src/dma.c":             ("MIX", 12),
    "Core/Src/laser.c":           ("USER", 0),
    "Core/Src/image.c":           ("USER", 0),
    "Core/Src/step_motor.c":      ("USER", 0),
    "Core/Src/configure.c":       ("USER", 0),
    "Core/Src/CRC.c":             ("USER", 0),
    # ---- 固件 Inc ----
    "Core/Inc/stm32f4xx_hal_conf.h":("GEN", 0),
    "Core/Inc/tf_card.h":         ("MIX", 90),
    "Core/Inc/oled.h":            ("USER", 0),
    "Core/Inc/tf_image.h":        ("AI", 0),
    "Core/Inc/main.h":            ("MIX", 5),
    "Core/Inc/tf_fat.h":          ("AI", 0),
    "Core/Inc/configure.h":       ("MIX", 2),
    "Core/Inc/usart.h":           ("USER", 0),
    "Core/Inc/stm32f4xx_it.h":    ("GEN", 0),
    "Core/Inc/tim.h":             ("USER", 0),
    "Core/Inc/usb_otg.h":         ("GEN", 0),
    "Core/Inc/spi.h":             ("GEN", 0),
    "Core/Inc/sdio.h":            ("GEN", 0),
    "Core/Inc/i2c.h":             ("GEN", 0),
    "Core/Inc/dma.h":             ("GEN", 0),
    "Core/Inc/adc.h":             ("GEN", 0),
    "Core/Inc/gpio.h":            ("GEN", 0),
    "Core/Inc/bsp_delay.h":       ("USER", 0),
    "Core/Inc/test.h":            ("AI", 0),
    "Core/Inc/image.h":           ("USER", 0),
    "Core/Inc/Bluetooth.h":       ("USER", 0),
    "Core/Inc/laser.h":           ("USER", 0),
    "Core/Inc/limit.h":           ("USER", 0),
    "Core/Inc/CRC.h":             ("USER", 0),
    "Core/Inc/step_motor.h":      ("USER", 0),
    # ---- Qt ----
    "widget.cpp":   ("MIX", 350),
    "serialio.cpp": ("MIX", 253),
    "serialio.h":   ("MIX", 122),
    "widget.h":     ("MIX", 32),
    "main.cpp":     ("AI", 0),
    "ui_widget.h":  ("GEN", 0),
    "widget.ui":    ("USER", 0),
}

tot = {"GEN":0, "USER":0, "AI":0, "MIXU":0, "MIXA":0}
rows = []
seen = set()

for rel, (kind, ai) in SPEC.items():
    base = QT if rel.startswith(("widget","serialio","main.cpp","ui_widget")) else FW
    p = os.path.join(base, rel)
    n = lines(p)
    seen.add(os.path.normcase(p))
    if kind == "MIX":
        ai = min(ai, n)
        tot["MIXA"] += ai; tot["MIXU"] += n - ai
        rows.append((rel, n, "混合", n-ai, ai))
    else:
        tot[kind] += n
        rows.append((rel, n, kind, n if kind=="USER" else 0, n if kind=="AI" else 0))

# 找漏掉的文件
missing = []
for base, sub in ((FW, "Core/Src"), (FW, "Core/Inc"), (QT, "")):
    d = os.path.join(base, sub) if sub else base
    for fn in sorted(os.listdir(d)):
        if not fn.endswith((".c",".h",".cpp",".ui")):
            continue
        p = os.path.join(d, fn)
        if os.path.normcase(p) not in seen:
            missing.append((os.path.relpath(p, ROOT), lines(p)))

print("=== 归属明细（只列非生成）===")
for rel, n, kind, u, a in sorted(rows, key=lambda x: -x[1]):
    if kind == "GEN":
        continue
    print("  %-32s %5d 行  %-4s  你%5d / AI%5d" % (rel, n, kind, u, a))

print("\n=== 未归类文件（若有）===")
for rel, n in missing:
    print("  %-45s %5d 行" % (rel, n))

gen_total = tot["GEN"] + sum(n for _, n in missing if False)
user_total = tot["USER"] + tot["MIXU"]
ai_total = tot["AI"] + tot["MIXA"]
allc = gen_total + user_total + ai_total

print("\n=== 汇总 ===")
print("工具生成(ST/CubeMX/uic) : %6d 行  %5.1f%%" % (gen_total, 100*gen_total/allc))
print("用户原创               : %6d 行  %5.1f%%" % (user_total, 100*user_total/allc))
print("AI 编写                : %6d 行  %5.1f%%" % (ai_total, 100*ai_total/allc))
print("总计                   : %6d 行" % allc)
biz = user_total + ai_total
print("\n扣除工具生成后的业务代码 %d 行：" % biz)
print("  用户 %5.1f%%  /  AI %5.1f%%" % (100*user_total/biz, 100*ai_total/biz))
