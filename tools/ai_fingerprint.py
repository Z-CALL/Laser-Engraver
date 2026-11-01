# -*- coding: utf-8 -*-
"""AI 代码指纹打分：基于代码本身的书写习惯，不看 git。
判据（均为嵌入式/Qt 代码里可观测的书写特征）：
  A. 严格类型纪律：0U/U 后缀、显式窄化强转  -> AI 被 -Wall -Wextra 逼出来的习惯
  B. 文档化程度：Doxygen @brief/@param、分节横幅 /* ==== */
  C. 标记符：★ ⚠（复盘式标注）
  D. 缩进一致性：TAB(人类编辑器习惯) vs 统一 4 空格
  E. 注释密度与"为什么"句式
人类手写代码通常：TAB、注释极稀、裸魔数无强转、无 Doxygen。
"""
import os, re

ROOT = r"C:/Users/27594/Desktop/laser-/03-10.28.22.44/Laser-Engraver"

RE_USUF   = re.compile(r'\b\d+U\b')
RE_CAST   = re.compile(r'\((?:u?int(?:8|16|32)_t|quint(?:8|16|32)|char|unsigned char)\)\s*\(')
RE_DOXY   = re.compile(r'@(brief|param|retval|note|attention)\b')
RE_BANNER = re.compile(r'/\*+\s*=+')
RE_MARK   = re.compile(r'[★⚠]')
RE_WHY    = re.compile(r'为什么|务必|必须|不要|否则|根源|本质|踩|坑')
RE_CJK    = re.compile(r'[\u4e00-\u9fff]')

def scan(p):
    raw = open(p, 'rb').read().decode('utf-8', 'replace')
    lines = [l.rstrip('\r') for l in raw.split('\n')]
    n = len(lines)
    blank = sum(1 for l in lines if not l.strip())
    code = [l for l in lines if l.strip() and not l.strip().startswith(('//','*','/*'))]
    nc = max(1, len(code))
    tab = sum(1 for l in lines if l.startswith('\t'))
    sp4 = sum(1 for l in lines if l.startswith('    ') and not l.startswith('     '))
    cmt = sum(1 for l in lines if l.strip().startswith(('//','*','/*')))
    if n - blank:
        blank_ratio = blank / (n - blank)
    else:
        blank_ratio = 0
    return dict(
        n=n, code=len(code),
        usu=len(RE_USUF.findall(raw)) / nc * 100,
        cast=len(RE_CAST.findall(raw)) / nc * 100,
        doxy=len(RE_DOXY.findall(raw)),
        banner=len(RE_BANNER.findall(raw)),
        mark=len(RE_MARK.findall(raw)),
        why=len(RE_WHY.findall(raw)),
        cjk=len(RE_CJK.findall(raw)) / nc * 10,
        tabp=100.0*tab/max(1, tab+sp4),
        cmtp=100.0*cmt/max(1, n-blank),
        blankr=blank_ratio*100,
    )

files = []
for sub in ('F405RGT6/Core/Src', 'F405RGT6/Core/Inc', 'Qt'):
    d = os.path.join(ROOT, sub)
    for fn in sorted(os.listdir(d)):
        if fn.endswith(('.c','.h','.cpp')):
            files.append((os.path.join(d, fn), fn))

# 明确由 ST/CubeMX/uic 生成的，跳过
GEN = {'system_stm32f4xx.c','stm32f4xx_hal_conf.h','stm32f4xx_hal_msp.c','adc.c','spi.c',
       'i2c.c','usb_otg.c','gpio.c','dma.c','sdio.c','tim.c','stm32f4xx_it.c',
       'adc.h','spi.h','i2c.h','usb_otg.h','gpio.h','dma.h','sdio.h','tim.h',
       'usart.h','usart.c','stm32f4xx_it.h','ui_widget.h','main.h','configure.h'}

print("%-20s %5s %6s %6s %5s %5s %5s %5s %6s %6s" % (
    "文件","代码行","U后缀%","强转%","Doxy","横幅","★⚠","为什么","TAB%","注释%"))
print("-"*92)
for p, fn in files:
    if fn in GEN: continue
    r = scan(p)
    if r['n'] < 20: continue
    print("%-20s %5d %6.1f %6.1f %5d %5d %5d %5d %5.0f%% %5.1f%%" % (
        fn, r['code'], r['usu'], r['cast'], r['doxy'], r['banner'],
        r['mark'], r['why'], r['tabp'], r['cmtp']))
