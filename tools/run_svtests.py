#!/usr/bin/env python3
"""sv-tests(ext/sv-tests)로 시뮬레이터를 채점한다. 판정 기준은 원본 tools/runner와 같다.

사용: tools/run_svtests.py [--sim build/vsim | --icarus | --verilator] [경로 정규식]
"""
import resource, argparse, collections, concurrent.futures as cf, glob, os, re, shutil, subprocess, tempfile

# 테스트 하나가 메모리를 독점하지 못하게 제한
def limit(): resource.setrlimit(resource.RLIMIT_AS, (3 << 30, 3 << 30))

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SVT = os.path.join(ROOT, "ext/sv-tests/tests"); UVM = os.path.join(ROOT, "ext/uvm-core/src")

def meta(fn):
    m = {}
    for l in open(fn, encoding="latin1"):
        x = re.search(r"^:([a-zA-Z_-]+):\s*(.+)", l)
        if x: m[x.group(1).lower()] = x.group(2).strip()
    m.setdefault("type", "parsing elaboration"); m["fail"] = "should_fail_because" in m or m.get("should_fail") == "1"
    m.setdefault("tags", ""); m["defines"] = m.get("defines", "").split()
    m["files"] = m.get("files", fn).split(); m["incdirs"] = [os.path.join(SVT, d) for d in m.get("incdirs", os.path.dirname(fn)).split()]
    for k in ("simulation", "elaboration", "parsing", "preprocessing"):
        if k in m["type"].split(): m["mode"] = k; break
    return m

def asserts_ok(log):
    for line in log.split("\n"):
        p = re.search(r":([a-z]+):(.*)", line.strip())
        if p and p.group(1) == "assert":
            try:
                if not eval(p.group(2)): return False
            except Exception: return False
    return True

def one(fn, a):
    m = meta(fn); wd = tempfile.mkdtemp(prefix="svt")
    try:
        inc, files, defs = m["incdirs"], m["files"], m["defines"]
        if "uvm" in m["tags"].split(): inc = [UVM] + inc; files = [UVM + "/uvm_pkg.sv"] + files; defs = defs + ["UVM_NO_DPI"]
        top = ["-s", m["top_module"]] if m.get("top_module") else []
        if a.icarus:
            cmd = ["iverilog", "-g2012", "-o", "o.vvp"] + {"preprocessing": ["-E"], "parsing": ["-tnull"]}.get(m["mode"], []) + top
            cmd += ["-I" + i for i in inc] + ["-D" + d for d in defs] + files
            if m["mode"] == "simulation": cmd = ["sh", "-c", '"$@" && vvp o.vvp', "x"] + cmd
        else:
            cmd = [a.sim, "-g2017"] + {"preprocessing": ["-E"], "parsing": ["--parse-only"], "elaboration": ["--compile-only"]}.get(m["mode"], []) + top
            cmd += ["-I" + i for i in inc] + ["-D" + d for d in defs] + files
        try:
            p = subprocess.run(cmd, cwd=wd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, preexec_fn=limit, timeout=min(a.timeout, int(m.get("timeout", 30))))
            rc, log = p.returncode, p.stdout.decode("latin1")
        except subprocess.TimeoutExpired: return fn, "TIMEOUT"
        if rc < 0 or rc >= 126: return fn, "CRASH"
        if m["fail"]: return fn, "pass" if rc else "NOERR"
        if rc: return fn, "ERROR"
        return fn, "pass" if m["mode"] != "simulation" or asserts_ok(log) else "ASSERT"
    finally: shutil.rmtree(wd, ignore_errors=True)

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--sim", default=os.path.join(ROOT, "build/vsim")); p.add_argument("--icarus", action="store_true")
    p.add_argument("-j", type=int, default=os.cpu_count()); p.add_argument("--timeout", type=int, default=60); p.add_argument("pat", nargs="?")
    a = p.parse_args(); a.sim = os.path.abspath(a.sim)
    tests = sorted(glob.glob(SVT + "/**/*.sv", recursive=True))
    if a.pat: tests = [t for t in tests if re.search(a.pat, t)]
    with cf.ThreadPoolExecutor(a.j) as ex: res = dict(ex.map(lambda f: one(f, a), tests))
    out = os.path.join(ROOT, "build", "svtests-icarus.txt" if a.icarus else "svtests.txt"); os.makedirs(os.path.dirname(out), exist_ok=True)
    rel = lambda f: os.path.relpath(f, SVT)
    if not a.pat:
        old = dict(l.split()[:2] for l in open(out)) if os.path.exists(out) else {}
        worse = [rel(k) for k, r in res.items() if r != "pass" and old.get(rel(k)) == "pass"]
        with open(out, "w") as f:
            for k in tests: f.write(f"{rel(k)} {res[k]}\n")
        if worse: print("새로 깨진 테스트:", " ".join(worse[:60]))
    else:
        for k in tests: print(rel(k), res[k])
    by = collections.defaultdict(list)
    for k, r in res.items(): by[rel(k).split("/")[0]].append(r)
    for k in sorted(by, key=lambda s: [int(x) if x.isdigit() else x for x in re.split(r"(\d+)", s)]):
        print(f"  {k}: {by[k].count('pass')}/{len(by[k])}")
    print(f"sv-tests 합계: {list(res.values()).count('pass')}/{len(res)}")
main()
