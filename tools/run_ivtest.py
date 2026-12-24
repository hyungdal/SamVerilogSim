#!/usr/bin/env python3
"""Icarus 공식 회귀 테스트(ext/iverilog/ivtest)로 시뮬레이터를 채점한다.

사용: tools/run_ivtest.py [--sim build/vsim | --icarus] [--list vlg,sv,vvp] [이름 정규식]
결과는 build/ivtest-<list>.txt 에 저장하고, 직전 결과와 비교해 새로 깨진 테스트를 알린다.
CE(컴파일 오류 기대) 테스트는 오류 종료 여부만 본다. NI/EF/TE와 VPI 테스트는 제외한다.
"""
import resource, argparse, concurrent.futures as cf, json, os, re, shutil, subprocess, sys, tempfile

# 테스트 하나가 메모리를 독점하지 못하게 제한
def limit(): resource.setrlimit(resource.RLIMIT_AS, (3 << 30, 3 << 30))

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IVT = os.path.join(ROOT, "ext/iverilog/ivtest")

def read_list(name):
    for line in open(os.path.join(IVT, f"regress-{name}.list")):
        t = line.split("#")[0].split()
        if t: yield t

def load(lists):
    tests = {}
    for ln in lists:
        for t in read_list(ln):
            if ln == "vvp":
                try: j = json.load(open(os.path.join(IVT, t[1])))
                except Exception: continue
                tests[t[0]] = dict(list=ln, type=j["type"], src="ivltests/" + j["source"],
                    args=list(j.get("iverilog-args", [])), gold=j.get("gold"), gkind="vvp",
                    vpi=bool(j.get("vpi-sources")), rargs=j.get("vvp-args-extended", []), top=None, diff=None)
            else:
                if len(t) < 3: continue
                ty = t[1].split(",")
                d = dict(list=ln, type=ty[0], src=f"./{t[2]}/{t[0]}.v", args=ty[1:], gold=None, gkind="old",
                         vpi=False, rargs=[], top=None, diff=None, unordered=False)
                for x in t[3:]:
                    if x.startswith("gold="): d["gold"] = x[5:]
                    elif x.startswith("unordered="): d["gold"] = x[10:]; d["unordered"] = True
                    elif x.startswith("diff="): d["diff"] = x[5:].split(":")
                    else: d["top"] = x
                if ln == "sv": d["args"].insert(0, "-g2009")
                tests[t[0]] = d
    return {k: v for k, v in tests.items() if v["type"] in ("normal", "CE", "CO", "CN", "RE") and not v["vpi"]}

GEN = re.compile(r"-g(1995|2001(-noconfig)?|20\d\d(-sv)?|2x|[12])$")
NOISE = re.compile(r"\$finish called|\$stop called|^VCD (info|warning)|^LXT2 info|^FST info")
def norm(s): return [l.rstrip() for l in s.splitlines() if not NOISE.search(l)]

def run(cmd, cwd, to):
    try:
        p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, stdin=subprocess.DEVNULL, preexec_fn=limit, timeout=to)
        return p.returncode, p.stdout.decode("latin1"), p.stderr.decode("latin1")
    except subprocess.TimeoutExpired:
        return 124, "", "timeout"

def one(name, t, a):
    wd = tempfile.mkdtemp(prefix="ivt")
    try:
        for d in ("ivltests", "gold", "contrib"): os.symlink(os.path.join(IVT, d), os.path.join(wd, d))
        for d in ("work", "log"): os.mkdir(os.path.join(wd, d))
        args = list(t["args"]) + (["-s", t["top"]] if t["top"] else [])
        if not any(GEN.match(x) for x in args): args.insert(0, "-g2005")   # iverilog의 기본 세대
        if t["list"] == "vvp": args.append("-D__ICARUS_UNSIZED__")
        if not a.icarus: args.insert(0, "-D__ICARUS__")   # iverilog가 스스로 정의한다. 이 매크로로 켜지는 검사까지 채점한다
        co = t["type"] in ("CO", "CN", "CE")
        if a.icarus:
            rc, out, err = run(["iverilog", "-o", "work/a.out"] + args + [t["src"]], wd, 60)
            if rc == 0 and not co: cmsg = err; rc, out, err = run(["vvp", "work/a.out"] + t["rargs"], wd, a.timeout); err = cmsg
        else:
            rc, out, err = run([a.sim] + (["--compile-only"] if co else []) + args + [t["src"]] + t["rargs"], wd, a.timeout)
        if rc == 124: return name, "TIMEOUT"
        if rc < 0 or rc >= 128: return name, "CRASH"
        if t["type"] == "CE": return name, "pass" if rc else "NOERR"
        if t["type"] == "RE": return name, "pass" if rc else "NOERR"
        if co: return name, "pass" if rc == 0 else "COMPILE"
        if rc == 2 and not a.icarus: return name, "COMPILE"
        if t["gold"]:
            g = f"gold/{t['gold']}" + ("-vvp-stdout.gold" if t["gkind"] == "vvp" else "")
            gp = os.path.join(wd, g)
            exp = norm(open(gp, encoding="latin1").read()) if os.path.exists(gp) else []
            got = norm(out)
            if t["gkind"] == "old":   # 옛 목록의 gold는 컴파일 메시지가 섞여 있어 그 줄은 빼고 비교
                f = lambda L: [l for l in L if not re.match(r"^(\./)?ivltests/.*(warning|error|sorry|:\s+:)|^(ERROR|WARNING|SORRY): |^\s+:|^Elaboration|^\d+ error", l)]
                exp, got = f(exp), f(got)
                full = f(norm(err + out))   # gold에는 컴파일 때의 Warning도 들어 있다
                if exp == full: got = full
            if t.get("unordered"): exp, got = sorted(exp), sorted(got)
            return name, "pass" if exp == got else "GOLD"
        if t["diff"]:
            f1, f2, sk = (t["diff"] + ["0"])[:3]
            try:
                d1 = open(os.path.join(wd, f1), encoding="latin1").readlines()[int(sk or 0):]
                d2 = open(os.path.join(wd, f2), encoding="latin1").readlines()[int(sk or 0):]
            except OSError: return name, "NOFILE"
            return name, "pass" if d1 == d2 else "DIFF"
        return name, "pass" if any(l.strip() == "PASSED" for l in out.splitlines()) else "NOPASS"
    finally:
        shutil.rmtree(wd, ignore_errors=True)

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--sim", default=os.path.join(ROOT, "build/vsim")); p.add_argument("--icarus", action="store_true")
    p.add_argument("--list", default="vlg,sv,vvp"); p.add_argument("-j", type=int, default=os.cpu_count())
    p.add_argument("--timeout", type=int, default=20); p.add_argument("-v", action="store_true"); p.add_argument("pat", nargs="?")
    a = p.parse_args(); a.sim = os.path.abspath(a.sim)
    tests = load(a.list.split(","))
    if a.pat: tests = {k: v for k, v in tests.items() if re.search(a.pat, k)}
    with cf.ThreadPoolExecutor(a.j) as ex: res = dict(ex.map(lambda kv: one(kv[0], kv[1], a), tests.items()))
    out = os.path.join(ROOT, "build", f"ivtest-{'icarus-' if a.icarus else ''}{a.list.replace(',', '+')}.txt")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if not a.pat:
        old = dict(l.split()[:2] for l in open(out)) if os.path.exists(out) else {}
        worse = [k for k, r in res.items() if r != "pass" and old.get(k) == "pass"]
        with open(out, "w") as f:
            for k in sorted(res): f.write(f"{k} {res[k]} {tests[k]['list']} {tests[k]['type']}\n")
        if worse: print("새로 깨진 테스트:", " ".join(sorted(worse)[:60]))
    else:
        for k in sorted(res): print(k, res[k], tests[k]["type"], tests[k]["src"], " ".join(tests[k]["args"]), tests[k]["gold"] or "")
    for ln in a.list.split(","):
        r = [res[k] for k in res if tests[k]["list"] == ln]
        bad = {x: r.count(x) for x in sorted(set(r)) if x != "pass"}
        print(f"ivtest/{ln}: {r.count('pass')}/{len(r)}  {bad}")
    print(f"ivtest 합계: {list(res.values()).count('pass')}/{len(res)}")
if __name__ == "__main__": main()
