#!/usr/bin/env python3
"""제약 풀이기 퍼저: 무작위 제약 식을 만들고, 풀이기의 결과를 전수 탐색과 견준다.

사용: tools/fuzz_cons.py [--seed N] [--n 클래스 수] [--depth 깊이] > f.sv && build/vsim f.sv
만든 테스트는 클래스마다 제약 식 하나를 두고
  - 난수 변수의 모든 값 조합에 대해 같은 식을 절차 코드로 계산해 해의 수를 세고(시뮬레이터의 식 계산이 기준이다)
  - randomize()가 해가 있을 때만 1을 돌려주는지, 돌려준 값이 식을 만족하는지 본다.
끝에 "fails=0 (...)"이 나오면 통과. 어긋나면 그 클래스의 식과 값을 찍는다.

풀이기는 x가 낀 값을 만족하지 않는 것으로 본다(18.3: 제약에 x, z는 쓸 수 없다). 그래서 0으로 나누는 해만 있을 때
randomize()가 0을 돌려주는 것은 맞는 동작이고 "xonly"로 센다. 나눗수가 0이 아닌 해가 있는데 0을 돌려주면 실패다.
"""
import argparse, random

ap = argparse.ArgumentParser()
ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--n", type=int, default=100)
ap.add_argument("--depth", type=int, default=3)
ap.add_argument("--x", action="store_true", help="상태 변수에 x, z를 넣는다. 풀이기는 x가 든 값을 통째로 x로 보므로 '해가 있는데 0'이 나올 수 있다")
args = ap.parse_args()
R = random.Random(args.seed)

RAND = [("a", "bit [2:0]", 3), ("b", "bit signed [3:0]", 4), ("c", "bit [1:0]", 2), ("d", "logic [2:0]", 3)]
STATE = [("k1", "int"), ("k2", "bit [3:0]"), ("k3", "bit signed [2:0]"), ("k4", "logic [3:0]")]

cat = 0      # 연결식 안에서는 폭 없는 상수를 쓸 수 없다
divs = []    # 이 식의 나눗수. None이 있으면 "0으로 나누지 않는 해"를 셀 수 없다

def lit():
    k = R.randrange(2, 6) if cat else R.randrange(6)
    if k == 0: return str(R.randrange(0, 9))
    if k == 1: return "-%d" % R.randrange(1, 9)
    if k == 2: w = R.randrange(1, 6); return "%d'd%d" % (w, R.randrange(1 << w))
    if k == 3: w = R.randrange(2, 6); return "%d'sd%d" % (w, R.randrange(1 << (w - 1)))
    if k == 4: return "4'b%s" % "".join(R.choice("01") for _ in range(4))
    return "8'h%02x" % R.randrange(256)

def leaf():
    k = R.randrange(10)
    if k < 5:
        n, _, w = R.choice(RAND); s = R.randrange(6)
        if s == 0: return "%s[%d]" % (n, R.randrange(w))
        if s == 1 and w > 1: hi = R.randrange(1, w); lo = R.randrange(0, hi + 1); return "%s[%d:%d]" % (n, hi, lo)
        return n
    if k < 7: return R.choice(STATE)[0]
    return lit()

BIN = ["+", "-", "*", "/", "%", "&", "|", "^", "~^", "<<", ">>", "<<<", ">>>", "<", "<=", ">", ">=", "==", "!=", "&&", "||", "->", "<->"]
UN = ["-", "~", "!", "&", "|", "^", "~&", "~|", "~^"]

def sub(d):     # 연결식의 피연산자
    global cat
    cat += 1; e = expr(d); cat -= 1
    return e

def binary(d):
    op = R.choice(BIN); l = expr(d)
    if op not in ("/", "%"): return "(%s %s %s)" % (l, op, expr(d))
    if R.randrange(3) == 0: divs.append(None); return "(%s %s %s)" % (l, op, expr(d))
    r = expr(d); divs.append(r)   # 캐스트의 피연산자는 문맥과 무관하게 계산되므로 unsigned'(r) != 0 으로 똑같이 검사할 수 있다
    return "(%s %s %s'(%s))" % (l, op, R.choice(["signed", "unsigned"]), r)

def expr(d):
    if d <= 0 or R.randrange(8) == 0: return leaf()
    k = R.randrange(23)
    if k < 11: return binary(d - 1)
    if k < 13: return "(%s(%s))" % (R.choice(UN), expr(d - 1))
    if k == 13: return "(%s ? %s : %s)" % (expr(d - 1), expr(d - 1), expr(d - 1))
    if k == 14: return "{%s, %s}" % (sub(d - 1), sub(d - 1))
    if k == 15: return "{%d{%s}}" % (R.randrange(1, 4), sub(d - 1))
    if k == 16:
        items = []
        for _ in range(R.randrange(1, 4)):
            items.append("[%s:%s]" % (expr(d - 2), expr(d - 2)) if R.randrange(2) else expr(d - 2))
        return "(%s inside {%s})" % (expr(d - 1), ", ".join(items))
    if k == 17: return "%s'(%s)" % (R.choice(["signed", "unsigned", "3", "6", "int"]), expr(d - 1))
    if k == 18: return "%s(%s)" % (R.choice(["$countones", "$onehot", "$onehot0"]), expr(d - 1))
    if k == 20: return "(%s %s 4'b%s)" % (expr(d - 1), R.choice(["==?", "!=?"]), "".join(R.choice("01xz?") for _ in range(4)))   # 오른쪽의 x, z는 "아무 값"이다
    if k == 21: return "(%s ** %s)" % (expr(d - 1), R.choice(["0", "1", "2", "3", "2'd2", "k2"]) if not cat else "2'd%d" % R.randrange(4))   # 지수는 상태 식만 된다
    return "(%s %s %s)" % (expr(d - 1), R.choice(["==", "<", "!=", ">=", "&&", "||"]), expr(d - 1))

print("// tools/fuzz_cons.py --seed %d --n %d --depth %d" % (args.seed, args.n, args.depth))
print("int fails = 0, nsat = 0, nunsat = 0, nxonly = 0;")
for i in range(args.n):
    while True:
        divs.clear(); e = expr(args.depth)
        if any(n in e for n, _, _ in RAND): break
    xs = False
    print("class C%d;" % i)
    for n, t, _ in RAND: print("  rand %s %s;" % (t, n))
    for n, t in STATE:
        v = str(R.randrange(-3, 12) if t == "int" else R.randrange(0, 16))
        if n == "k4" and args.x and R.randrange(4) == 0: v = "4'b1x0z"; xs = True
        print("  %s %s = %s;" % (t, n, v))
    print("  constraint cc { %s; }" % e)
    print("  function bit holds(); if (%s) return 1; return 0; endfunction" % e)
    exact = not xs and None not in divs
    print("  function bit clean(); %sreturn %d; endfunction" % ("".join("if (unsigned'(%s) != 0) ; else return 0; " % r for r in divs if r), exact))
    print("  function void run();")
    print("    int n = 0, nc = 0, ok;")
    print("    for (int ia = 0; ia < 8; ia++) for (int ib = 0; ib < 16; ib++) for (int ic = 0; ic < 4; ic++) for (int id = 0; id < 8; id++) begin a = ia; b = ib; c = ic; d = id; if (holds()) begin n++; nc += clean(); end end")
    print("    if (nc > 0) nsat++; else if (n > 0) nxonly++; else nunsat++;")
    print("    repeat (3) begin ok = randomize();")
    print("      if (ok ? n == 0 : nc > 0) begin fails++; $display(\"C%d: randomize=%%0d but %%0d solutions (%%0d without x)\", ok, n, nc); break; end" % i)
    print("      if (ok && !holds()) begin fails++; $display(\"C%d: a=%%0d b=%%0d c=%%0d d=%%0d does not hold\", a, b, c, d); break; end" % i)
    print("    end")
    print("  endfunction")
    print("endclass")
print("module fuzz;")
print("  initial begin")
for i in range(args.n): print("    begin C%d o = new; o.run(); end" % i)
print("    $display(\"fails=%0d (solvable %0d, unsolvable %0d, xonly %0d)\", fails, nsat, nunsat, nxonly);")
print("  end")
print("endmodule")
