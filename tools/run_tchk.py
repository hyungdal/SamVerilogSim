#!/usr/bin/env python3
"""타이밍 체크를 Icarus의 VPI 테스트로 확인한다. run_ivtest.py는 VPI 테스트를 채점하지 않는다.

테스트 원본의 감시 호출($shc_watch 등)에는 위반이 나야 할 시각이 적혀 있다. 그 호출을 뺀 사본을 돌려
"Timing violation:" 줄의 시각 목록과 비교한다. 시각은 전체 정밀도 단위로 비교한다.
사용: tools/run_tchk.py [-v] [--sdf] [이름 정규식]   (--sdf: SDF를 읽는 테스트도 넣는다)
"""
import argparse, collections, concurrent.futures as cf, glob, json, os, re, shutil, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_ivtest as r

NAME = re.compile(r"^(setup|hold|width|period|rec|removal|timing|paired|pulse)")
TASK = r"\$(?:shc?|rrc?|pulse|width|period|notifier|setuphold|recrem|sdf_tchk|tchk|gate)_(?!annotate)\w+"
CALL = re.compile(TASK + r"\s*(\((?:[^()]|\([^()]*\))*\))?\s*;")
WATCH = re.compile(r"\$(?:shc?|rrc?)_watch\s*\(((?:[^()]|\([^()]*\))*)\)\s*;")
PULSE = re.compile(r"\$pulse_watch\s*\(([^)]*)\)\s*;")
HIST = re.compile(r"(?:width|period)_history_check\s*#\(([^)]*)\)")
UNIT = {"s": 0, "ms": -3, "us": -6, "ns": -9, "ps": -12, "fs": -15}

def nums(a): return [int(x) for x in a]
def ifdefs(src, defs):   # `ifdef 가지 고르기. 기대 시각을 셀 때 쓰지 않는 가지를 뺀다
    out, st = [], []   # st: [지금 가지를 쓰는지, 앞에서 고른 가지가 있는지]
    for l in src.splitlines():
        m = re.match(r"\s*`(ifdef|ifndef|elsif|else|endif)\b\s*(\w*)", l)
        if not m: out.append(l if all(x[0] for x in st) else "")
        elif m[1] == "endif": st.pop()
        elif m[1] in ("else", "elsif"): on = not st[-1][1] and (m[1] == "else" or m[2] in defs); st[-1] = [on, st[-1][1] or on]
        else: on = (m[2] in defs) == (m[1] == "ifdef"); st.append([on, on])
    return "\n".join(out)
def expected(src):
    e = []
    for m in WATCH.finditer(src):
        a = [x.strip() for x in m[1].split(",")]; i = max(k for k, x in enumerate(a) if "'b" in x or x.startswith('"')); n = int(a[i + 1]); e += nums(a[i + 2:i + 2 + n])
    for m in PULSE.finditer(src): a = [x.strip() for x in m[1].split(",")]; e += nums(a[4:4 + int(a[3])])
    for m in HIST.finditer(src): a = [x.strip() for x in m[1].split(",")]; e += nums(a[1:1 + int(a[0])])
    return collections.Counter(e)

def one(n, j):
    src = open(f"{r.IVT}/ivltests/{j['source']}", encoding="latin1").read()
    args = j.get("iverilog-args", []); src = ifdefs(src, {a[2:].split("=")[0] for a in args if a.startswith("-D")})
    try: exp = expected(src)
    except (ValueError, IndexError): return n, "SKIP", "기대 시각을 읽지 못함"
    if not (WATCH.search(src) or PULSE.search(src) or HIST.search(src)): return n, "SKIP", "감시 호출이 없음"
    wd = tempfile.mkdtemp(prefix="tchk"); os.mkdir(f"{wd}/ivltests"); os.mkdir(f"{wd}/work")
    try:
        inc = set(re.findall(r'`include\s+"(?:ivltests/)?([^"]+)"', src))
        for f in glob.glob(f"{r.IVT}/ivltests/*.vh") + [f"{r.IVT}/ivltests/{j['source']}"] + [f"{r.IVT}/ivltests/{x}" for x in inc]:
            if os.path.exists(f): open(f"{wd}/ivltests/{os.path.basename(f)}", "w", encoding="latin1").write(CALL.sub(";", open(f, encoding="latin1").read()))
        for f in glob.glob(f"{r.IVT}/ivltests/*.sdf"): os.symlink(f, f"{wd}/ivltests/{os.path.basename(f)}")
        rc, out, err = r.run([f"{r.ROOT}/build/vsim"] + args + [f"ivltests/{j['source']}"], wd, 20)
        if rc == 2: return n, "COMPILE", next((l for l in err.splitlines() if "error:" in l), "")[:200]
        # 메시지의 시각은 모듈 단위다. 위반한 줄의 모듈에 걸린 `timescale로 전체 정밀도 단위로 되돌린다
        ts = [(m.start(), len(m[1]) - 1 + UNIT[m[2]], len(m[3]) - 1 + UNIT[m[4]]) for m in re.finditer(r"`timescale\s+(\d+)\s*(\w+)\s*/\s*(\d+)\s*(\w+)", src)]; p = min([x[2] for x in ts] or [0]); got = collections.Counter()
        pos = [0]
        for l in src.split("\n"): pos.append(pos[-1] + len(l) + 1)
        for at, f, line in re.findall(r"^Timing violation: .* at (\S+) \(module.*?, ([^ ,]+):(\d+), scope=", out, re.M):
            u = [x[1] for x in ts if x[0] <= pos[int(line) - 1]] if f.endswith(j["source"]) else [x[1] for x in ts]; got[round(float(at) * 10 ** ((u or [0])[-1] - p))] += 1
        if got == exp: return n, "pass", ""
        return n, "FAIL", f"기대 {sorted(exp.elements())} 결과 {sorted(got.elements())}"
    finally: shutil.rmtree(wd, ignore_errors=True)

if __name__ == "__main__":
    p = argparse.ArgumentParser(); p.add_argument("-v", action="store_true"); p.add_argument("--sdf", action="store_true"); p.add_argument("pat", nargs="?")
    a = p.parse_args(); ts = {}
    for f in sorted(glob.glob(f"{r.IVT}/vvp_tests/*.json")):
        n = os.path.basename(f)[:-5]; j = json.load(open(f)) if NAME.match(n) and (not a.pat or re.search(a.pat, n)) else {}
        if not j.get("vpi-sources") or "-pfileline" in j or any("vlog95" in x for x in j.get("iverilog-args", [])): continue
        if not a.sdf and "sdf_annotate" in open(f"{r.IVT}/ivltests/{j['source']}", encoding="latin1").read(): continue
        ts[n] = j
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex: res = list(ex.map(lambda q: one(*q), ts.items()))
    for n, st, m in res:
        if st != "pass" or a.v: print(st, n, m)
    print(dict(collections.Counter(st for _, st, _ in res)))
