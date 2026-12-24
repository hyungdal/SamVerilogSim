#!/usr/bin/env python3
"""여러 파일의 정확한 문자열 치환을 한 번에 적용한다. 줄이 길어 줄 단위 편집이 어려운 src/용.

사용: tools/multiedit.py 편집파일. 형식:
  @@@ src/파일
  <<<
  원문
  ===
  새 글
  >>>
원문은 파일에 정확히 한 번 나와야 하고, 하나라도 어긋나면 아무것도 쓰지 않는다.
"""
import os, re, sys
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
txt = open(sys.argv[1], encoding="utf-8").read()
cur = None; files = {}; ok = True
for m in re.finditer(r"^@@@ ([^\n]+)$|^<<<\n(.*?)\n===\n(.*?)\n?>>>$", txt, re.S | re.M):
    if m.group(1):
        cur = m.group(1).strip(); files.setdefault(cur, open(os.path.join(root, cur), encoding="utf-8").read()); continue
    a, b = m.group(2), m.group(3); n = files[cur].count(a)
    if n != 1: print("원문 없음" if n == 0 else f"원문이 {n}번 나옴", cur, ":", a[:120]); ok = False; continue
    i = files[cur].index(a) + len(a); last = b.split("\n")[-1]
    if "//" in last and '"' not in last.split("//")[-1] and files[cur][i:i + 1] not in ("\n", ""):
        print("줄 중간에 // 주석이 들어감", cur, ":", last[-120:]); ok = False; continue
    files[cur] = files[cur].replace(a, b)
if not ok: sys.exit(1)
for f, s in files.items(): open(os.path.join(root, f), "w", encoding="utf-8").write(s)
print("적용:", *files)
