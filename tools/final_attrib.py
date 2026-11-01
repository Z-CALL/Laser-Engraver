# -*- coding: utf-8 -*-
"""最终归属：基于代码书写特征（缩进/注释/U后缀/强转/Doxygen/★/拼写错误）。
不看 git 记录。口径：源码文件总行数（含注释，因为 AI 产出大量注释）。"""

# (文件, 总行, 归属)  归属: AI / USER / GEN / MIX(用户,AI,生成)
T = [
    # ---- 固件 Src ----
    ("oled.c",            1088, ("MIX", 0, 1088, 0)),
    ("test.c",             806, ("AI",)),
    ("tf_card.c",          766, ("AI",)),
    ("tf_fat.c",           751, ("AI",)),
    ("tf_image.c",         417, ("AI",)),
    ("system_stm32f4xx.c", 748, ("GEN",)),
    ("main.c",             553, ("MIX", 400, 153, 0)),
    ("usart.c",            475, ("MIX", 95, 0, 380)),
    ("stm32f4xx_it.c",     405, ("MIX", 199, 56, 150)),
    ("Bluetooth.c",        243, ("USER",)),
    ("tim.c",              216, ("MIX", 66, 0, 150)),
    ("limit.c",            212, ("USER",)),
    ("sdio.c",             198, ("GEN",)),
    ("bsp_delay.c",        156, ("USER",)),
    ("adc.c",              129, ("GEN",)),
    ("spi.c",              118, ("GEN",)),
    ("usb_otg.c",          117, ("GEN",)),
    ("i2c.c",              117, ("GEN",)),
    ("gpio.c",             116, ("MIX", 36, 0, 80)),
    ("stm32f4xx_hal_msp.c", 83, ("GEN",)),
    ("dma.c",               72, ("MIX", 10, 12, 50)),
    ("laser.c",             12, ("USER",)),
    ("image.c",              6, ("USER",)),
    ("step_motor.c",         3, ("USER",)),
    ("configure.c",          3, ("USER",)),
    ("CRC.c",                3, ("USER",)),
    # ---- 固件 Inc ----
    ("stm32f4xx_hal_conf.h", 497, ("GEN",)),
    ("tf_card.h",            413, ("AI",)),
    ("oled.h",               298, ("MIX", 0, 298, 0)),
    ("tf_image.h",           170, ("AI",)),
    ("main.h",               139, ("MIX", 100, 0, 39)),
    ("tf_fat.h",             131, ("AI",)),
    ("configure.h",          122, ("USER",)),
    ("usart.h",               74, ("GEN",)),
    ("stm32f4xx_it.h",        73, ("GEN",)),
    ("tim.h",                 58, ("GEN",)),
    ("usb_otg.h",             53, ("GEN",)),
    ("spi.h",                 53, ("GEN",)),
    ("sdio.h",                53, ("GEN",)),
    ("i2c.h",                 53, ("GEN",)),
    ("dma.h",                 53, ("GEN",)),
    ("adc.h",                 53, ("GEN",)),
    ("gpio.h",                50, ("GEN",)),
    ("bsp_delay.h",           47, ("USER",)),
    ("test.h",                28, ("AI",)),
    ("image.h",               14, ("USER",)),
    ("Bluetooth.h",           11, ("USER",)),
    ("laser.h",               10, ("USER",)),
    ("limit.h",                9, ("USER",)),
    ("CRC.h",                  7, ("USER",)),
    ("step_motor.h",           4, ("USER",)),
    # ---- Qt ----
    ("widget.cpp",          2011, ("MIX", 0, 2011, 0)),
    ("serialio.cpp",        1834, ("MIX", 0, 1834, 0)),
    ("serialio.h",           458, ("MIX", 0, 458, 0)),
    ("widget.h",             227, ("MIX", 0, 227, 0)),
    ("main.cpp",             148, ("AI",)),
    ("ui_widget.h",           50, ("GEN",)),
    ("widget.ui",             21, ("USER",)),
]

u = a = g = 0
print("%-24s %6s  %-8s %6s %6s %6s" % ("文件", "总行", "判定", "你", "AI", "生成"))
print("-"*66)
for name, n, kind in sorted(T, key=lambda x: -x[1]):
    if kind[0] == "MIX":
        _, tu, ta, tg = kind
        u += tu; a += ta; g += tg
        print("%-24s %6d  %-8s %6d %6d %6d" % (name, n, "混合", tu, ta, tg))
    elif kind[0] == "AI":
        a += n; print("%-24s %6d  %-8s %6s %6d %6s" % (name, n, "AI", "-", n, "-"))
    elif kind[0] == "USER":
        u += n; print("%-24s %6d  %-8s %6d %6s %6s" % (name, n, "你写", n, "-", "-"))
    else:
        g += n; print("%-24s %6d  %-8s %6s %6s %6d" % (name, n, "生成", "-", "-", n))

tot = u + a + g
print("-"*66)
print("%-24s %6d            %6d %6d %6d" % ("合计", tot, u, a, g))
print()
print("占全部源码        : 你 %5.1f%%   AI %5.1f%%   生成 %5.1f%%" % (100*u/tot, 100*a/tot, 100*g/tot))
biz = u + a
print("占自写业务代码     : 你 %5.1f%%   AI %5.1f%%  （共 %d 行）" % (100*u/biz, 100*a/biz, biz))
fw = sum(n for _, n, k in T if k[0] in ('AI','USER','MIX') and _.endswith(('.c','.h')) and _ not in
         ('widget.cpp','serialio.cpp','serialio.h','widget.h','main.cpp','ui_widget.h','widget.ui'))
