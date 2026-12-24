#!/usr/bin/env python3
"""ivtest 실패의 첫 오류나 gold와의 diff를 한 번에 본다 (diff 왼쪽이 vsim).

사용: tools/why.py [-n 줄수] [-s] [-k 종류] sv|vlg|vvp [이름 정규식]   (-s: 테스트 원본의 앞부분도, -k: NOERR,COMPILE,NOPASS,GOLD)
"""
import argparse, concurrent.futures as cf, difflib, os, re, shutil, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_ivtest as r

def look(n, st, t, a):
    args = ["-D__ICARUS__"] + (["-D__ICARUS_UNSIZED__"] if t["list"] == "vvp" else []) + t["args"] + (["-s", t["top"]] if t["top"] else [])
    if not any(r.GEN.match(x) for x in args): args.insert(0, "-g2005")
    wd = tempfile.mkdtemp(prefix="why")   # 채점기와 같은 모양의 임시 폴더에서 돌린다
    try:
        for d in ("ivltests", "gold", "contrib"): os.symlink(os.path.join(r.IVT, d), os.path.join(wd, d))
        for d in ("work", "log"): os.mkdir(os.path.join(wd, d))
        rc, out, err = r.run([os.path.join(r.ROOT, "build/vsim")] + (["--compile-only"] if t["type"] in ("CO", "CN", "CE") else []) + args + [t["src"]] + t["rargs"], wd, 10)
    finally: shutil.rmtree(wd, ignore_errors=True)
    o = (err + out).splitlines(); s = [f"== {n} {st} {t['type']} {' '.join(t['args'])}"]
    if a.s and st != "COMPILE":
        src = [l.rstrip() for l in open(os.path.join(r.IVT, t["src"]), encoding="latin1") if l.strip()]; s += ["   " + l[:140] for l in src if not l.lstrip().startswith("//") or st == "NOERR"][:a.s]
    if st == "GOLD" and t["gold"]:
        g = f"{r.IVT}/gold/{t['gold']}"; g = g if os.path.exists(g) else g + "-vvp-stdout.gold"
        if os.path.exists(g): o = [x.rstrip() for x in difflib.unified_diff(o, open(g, encoding="latin1").read().splitlines(), "vsim", "gold", n=0, lineterm="")][2:]
        return "\n".join(s + [x[:180] for x in o[:a.n]])
    return "\n".join(s + [x[:180] for x in ([l for l in o if "error" in l] or o)[:a.n]])

if __name__ == "__main__":
    p = argparse.ArgumentParser(); p.add_argument("-n", type=int, default=3); p.add_argument("-s", type=int, nargs="?", const=12, default=0); p.add_argument("-k", default=""); p.add_argument("list"); p.add_argument("pat", nargs="?")
    a = p.parse_args(); ts = r.load([a.list]); rows = [l.split()[:2] for l in open(f"{r.ROOT}/build/ivtest-{a.list}.txt")]
    rows = [(n, st) for n, st in rows if n in ts and (re.search(a.pat, n) if a.pat else st != "pass") and (not a.k or st in a.k.split(","))]
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        for x in ex.map(lambda q: look(q[0], q[1], ts[q[0]], a), rows): print(x)
