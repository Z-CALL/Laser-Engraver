# -*- coding: utf-8 -*-
"""扫描源码风格指纹：注释密度/语言/缩进/特殊符号/行长。纯读文件，不看 git。"""
import os, re, sys, io

ROOT = r"C:/Users/27594/Desktop/laser-/03-10.28.22.44/Laser-Engraver"
CJK = re.compile(r'[\u4e00-\u9fff]')
MARK = re.compile(r'[★⚠→★☆█▌▍■□●○◆◇]')

def analyze(p):
    try:
        raw = open(p, 'rb').read().decode('utf-8', 'replace')
    except Exception as e:
        return None
    lines = raw.split('\n')
    n = len(lines)
    blank = 0; comment = 0; cjk_comment = 0; eng_comment = 0
    tab_lines = 0; sp4 = 0; sp2 = 0; mark_lines = 0
    total_len = 0; max_len = 0
    # 粗略识别注释行（// 或 * 开头或在注释块内）
    in_block = False
    for ln in lines:
        s = ln.rstrip('\r')
        if not s.strip():
            blank += 1
            continue
        total_len += len(s)
        max_len = max(max_len, len(s))
        if s.startswith('\t'):
            tab_lines += 1
        elif s.startswith('    ') and not s.startswith('     '):
            sp4 += 1
        elif s.startswith('  ') and not s.startswith('   '):
            sp2 += 1
        if MARK.search(s):
            mark_lines += 1
        st = s.strip()
        is_c = False
        if in_block:
            is_c = True
            if '*/' in st: in_block = False
        elif st.startswith('/*'):
            is_c = True
            if '*/' not in st: in_block = True
        elif st.startswith('//'):
            is_c = True
        if is_c:
            comment += 1
            if CJK.search(st): cjk_comment += 1
            else: eng_comment += 1
    code = n - blank - comment
    return dict(n=n, blank=blank, comment=comment, code=code,
                cjk=cjk_comment, eng=eng_comment, tab=tab_lines,
                sp4=sp4, sp2=sp2, mark=mark_lines,
                avg=total_len/max(1, n-blank), mx=max_len)

targets = []
for sub in ('F405RGT6/Core/Src', 'F405RGT6/Core/Inc', 'Qt'):
    d = os.path.join(ROOT, sub)
    for fn in sorted(os.listdir(d)):
        if fn.endswith(('.c', '.h', '.cpp', '.ui')):
            targets.append((sub, fn, os.path.join(d, fn)))

hdr = "%-28s %5s %5s %5s %6s %6s %5s %5s %5s %6s %6s" % (
    "文件", "总行", "代码", "注释", "注/码%", "中文注", "英文注", "TAB", "4空", "★标记", "均长")
print(hdr); print("-"*len(hdr))
rows = []
for sub, fn, p in targets:
    r = analyze(p)
    if not r: continue
    ratio = 100.0*r['comment']/max(1, r['code']+r['comment'])
    cjkp = 100.0*r['cjk']/max(1, r['comment'])
    rows.append((sub, fn, r, ratio, cjkp))
    print("%-28s %5d %5d %5d %5.1f%% %5d %5d %5d %5d %6d %6.0f" % (
        fn, r['n'], r['code'], r['comment'], ratio, r['cjk'], r['eng'],
        r['tab'], r['sp4'], r['mark'], r['avg']))
