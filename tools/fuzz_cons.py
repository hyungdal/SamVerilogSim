#!/usr/bin/env python3
"""제약 풀이기 퍼저: 무작위 제약 식을 만들고, 풀이기의 결과를 전수 탐색과 견준다.

사용: tools/fuzz_cons.py [--seed N] [--n 클래스 수] [--depth 깊이] [--arr | --soft | --fn | --uq | --pair] > f.sv && build/vsim f.sv
만든 테스트는 클래스마다 제약 식 하나를 두고
  - 난수 변수의 모든 값 조합에 대해 같은 식을 절차 코드로 계산해 해의 수를 세고(시뮬레이터의 식 계산이 기준이다)
  - randomize()가 해가 있을 때만 1을 돌려주는지, 돌려준 값이 식을 만족하는지 본다.
끝에 "fails=0 (...)"이 나오면 통과. 어긋나면 그 클래스의 식과 값을 찍는다.

풀이기는 x가 낀 값을 만족하지 않는 것으로 본다(18.3: 제약에 x, z는 쓸 수 없다). 그래서 0으로 나누는 해만 있을 때
randomize()가 0을 돌려주는 것은 맞는 동작이고 "xonly"로 센다. 나눗수가 0이 아닌 해가 있는데 0을 돌려주면 실패다.

--arr: 배열 제약을 본다(18.5.8). 난수 변수는 a, c, 고정 배열 v[3], 동적 배열 dy(크기 0~2)이고 제약은
  - 식 안의 난수 인덱스(v[c], a[c]), 축약 메서드(sum, product, and, or, xor와 with), dy.size()
  - foreach (v[j]) 식, foreach (dy[j]) 식, unique {…}
  - 연관 배열의 난수 인덱스: 상태 배열 am[int](키 서너 개)과 난수 배열 ra[bit signed [2:0]](키 둘). 없는 키를 읽으면 x다(am.exists로 센다)
이다. 범위를 벗어난 인덱스도 x를 만들므로 나눗수처럼 "x 없는 해"를 따로 센다. 크기는 원소보다 먼저 정해지지만(18.5.8.1)
풀이기가 실패한 크기를 빼고 다시 고르므로, 해가 있는 크기가 하나라도 있으면 1을 돌려줘야 한다.

--uq: unique인 배열 u(2~3비트 원소 4~6개)와 그 원소를 모두 더한 합을 본다(풀이기가 정렬된 쪽으로 푸는 꼴, DESIGN.md "unique와 합").
합은 u.sum(), with 절(int', byte' 등), 손으로 쓴 덧셈이고 가장 작은 합·큰 합 근처의 값이나 난수 a와 견준다. unique는 가끔 조건 아래에 둔다.
--depth는 쓰지 않는다. 한 클래스가 전수 탐색에 0.1초쯤 걸린다.

--pair: 한 배열 u(2~3비트 원소 4~6개)에 합을 둘이나 셋 건다(풀이기가 자리가 맞는 트리를 함께 내려가는 꼴, DESIGN.md "한 배열에 걸린 여러 합").
합은 `u.sum() with (item.index 조건 ? 항 : 0)`(앞쪽·뒤쪽·짝수 자리·한 자리, 거꾸로 쓴 조건, int'·longint'·제 폭 그대로·가중치가 붙은 항), 전체의 합, 손으로 쓴 덧셈이고
상수나 난수 a와 견준다. 원소의 범위와 빈 곳, 원소 사이의 제약을 가끔 더한다. 작은 합도 그 길로 보내는 검증용 빌드(-DCONS_NODE_MIN=2 -DCONS_PREP_MIN=2)로 돌려야 뜻이 있다. --depth는 쓰지 않는다.
`--pair --aff`는 합의 항을 원소의 식으로 쓴다(`item - 1`, `3 - item`, `2 * item + 1`, `item - item.index`, 두 갈래가 모두 원소의 식인 `c ? item : -item` 등. 풀이기가 원소의 합과 상수로 나눠 펴는 꼴, DESIGN.md "항이 원소의 식인 합").
`--pair --sub`는 합 대신 뺄셈이 낀 긴 식을 건다(`u[0] - u[1] + u[2] - …`, 괄호 안의 뺄셈, 단항 -, 제 폭에서 잘려 도는 차. 풀이기가 더하는 항과 빼는 항의 트리 둘로 묶는 꼴, DESIGN.md "뺄셈이 낀 긴 식").
`--pair --sb`는 클래스마다 `solve x before y`를 한두 개 더한다(x, y는 a, c, 배열 u 전체나 원소 둘 가운데서. 순환은 만들지 않는다). 순서는 해의 집합을 바꾸지 않으므로 검사는 같다.

--soft: soft와 순서를 본다(18.5.14, 18.5.4, 18.5.10). 클래스마다 꼭 지킬 제약 하나에 soft 제약 1~3개(뒤의 것이 우선순위가 높고,
마지막 것은 가끔 with 절에 둔다), 가끔 `disable soft 변수`, `변수 dist {…}`(가중치 0인 항목은 고를 수 없다), `solve 변수 before 변수`를 둔다.
지켜야 할 soft는 전수 탐색으로 정한다: 우선순위가 높은 것부터, 이미 지키기로 한 것과 함께 해가 있으면 지킨다.
randomize()의 결과가 꼭 지킬 제약과 그 soft들을 모두 만족하는지 본다. 0으로 나누는 식은 쓰지 않는다(해의 집합이 분명해야 한다).

--fn: 식 안에 난수 인자의 함수 호출을 넣는다(18.5.12: 함수 f1, f2와 메서드 m1, 풀이기가 펴지 못하는 $clog2). 인자의 변수가 먼저 정해지므로
해가 있어도 randomize()가 0을 돌려줄 수 있다. 그래서 "해가 없으면 0"과 "1이면 식을 만족한다"만 보고, 해가 있는데 0인 수는 ordered로 센다.
"""
import argparse, random, re

ap = argparse.ArgumentParser()
ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--n", type=int, default=100)
ap.add_argument("--depth", type=int, default=3)
ap.add_argument("--arr", action="store_true", help="배열 제약: 난수 인덱스, foreach, 축약 메서드, unique, size()")
ap.add_argument("--x", action="store_true", help="상태 변수에 x, z를 넣는다. 풀이기는 x가 든 값을 통째로 x로 보므로 '해가 있는데 0'이 나올 수 있다")
ap.add_argument("--soft", action="store_true", help="soft와 disable soft, dist, solve-before")
ap.add_argument("--fn", action="store_true", help="난수 인자의 함수 호출")
ap.add_argument("--uq", action="store_true", help="unique인 배열과 그 원소를 모두 더한 합")
ap.add_argument("--pair", action="store_true", help="한 배열에 걸린 여러 합(자리 조건이 붙은 합과 전체의 합)")
ap.add_argument("--aff", action="store_true", help="--pair와 함께: 합의 항을 원소의 식(item - 1, 3 * item + 2 등)으로 쓴다")
ap.add_argument("--sub", action="store_true", help="--pair와 함께: 합 대신 뺄셈이 낀 긴 식(u[0] - u[1] + u[2] - ...)을 건다. 풀이기가 더하는 항과 빼는 항의 트리 둘로 묶는다")
ap.add_argument("--prod", action="store_true", help="--pair와 함께: 합 대신 곱(product())을 건다. 풀이기가 마디의 값을 셈으로 굳힌다")
ap.add_argument("--sb", action="store_true", help="--pair와 함께: 합에 solve-before를 한두 개 붙인다(앞쪽이 합의 값에 걸린 변수·원소 하나·배열 전체인 경우)")
args = ap.parse_args()
R = random.Random(args.seed)

RAND = [("a", "bit [2:0]", 3), ("b", "bit signed [3:0]", 4), ("c", "bit [1:0]", 2), ("d", "logic [2:0]", 3)]
LOOP = "for (int ia = 0; ia < 8; ia++) for (int ib = 0; ib < 16; ib++) for (int ic = 0; ic < 4; ic++) for (int id = 0; id < 8; id++) begin a = ia; b = ib; c = ic; d = id;"   # RAND의 값을 모두 도는 머리
STATE = [("k1", "int"), ("k2", "bit [3:0]"), ("k3", "bit signed [2:0]"), ("k4", "logic [3:0]")]

if args.arr: RAND = [("a", "bit [1:0]", 2), ("c", "bit [1:0]", 2)]
cat = 0      # 연결식 안에서는 폭 없는 상수를 쓸 수 없다
divs = []    # 이 식에서 x가 생기지 않을 조건(절차 코드): 나눗수가 0이 아니다, 0의 음수 제곱이 아니다. None이 있으면 "x 없는 해"를 셀 수 없다
clean = []   # x가 생기지 않을 조건(절차 코드): 인덱스가 범위 안이다
loopv = []   # 지금 쓸 수 있는 반복 변수: (이름, 배열, 크기 식)

def index(n):   # 크기 n인 배열의 인덱스. 난수면 범위를 벗어날 수 있다
    k = R.randrange(8)
    if loopv and k < 3: e = loopv[-1][0]   # 다른 배열의 반복 변수일 수 있다(foreach (v[j])의 dy[j]). 범위 밖이면 2-state 원소도 x다
    elif k < 2 and isinstance(n, int): return str(R.randrange(n))
    elif k < 2: e = str(R.randrange(2))
    elif k < 5: e = R.choice(["c", "a", "c[0]", "a[1]", "(c & 1)", "(a + c)", "(c - 1)", "(a ^ c)"])
    elif k < 6: e = R.choice(["k2", "(k1 & 1)", "k3"])
    elif isinstance(n, int): return "(c %% %d)" % n
    else: e = "c[0]"
    clean.append("(int'(%s) inside {[0:%d]})" % (e, n - 1) if isinstance(n, int) else "(int'(%s) >= 0 && int'(%s) < %s)" % (e, e, n))
    return e

AMK = []; RAK = []   # 이 클래스의 연관 배열 am, ra에 있는 키
def akey(arr):   # 연관 배열의 인덱스. 키 형으로 바뀌므로(7.8.2) ra에서는 3비트로 잘린다
    k = R.randrange(8)
    if k < 1: e = str(R.choice(AMK if arr == "am" else RAK))
    elif loopv and k < 3: e = loopv[-1][0]
    elif k < 7: e = R.choice(["c", "a", "(a + c)", "(c - 1)", "(a - 2)", "(a ^ c)", "{a[0], c}", "(c * 2)", "-a", "(a - c)", "v[0]", "(v[1] - 1)", "v[c[0]]"])
    else: e = R.choice(["k3", "(k1 & 3)", "k2"])
    clean.append("%s.exists(%s)" % (arr, e)); return e

def reduce_(arr):
    m = R.choice(["sum", "sum", "sum", "product", "and", "or", "xor"]); k = R.randrange(5)
    if k < 2: return "%s.%s()" % (arr, m)
    global cat
    sv = loopv[:]; loopv.clear(); c0 = cat; cat = 0   # with 절 안에서는 바깥 반복 변수 대신 item을 쓴다
    w = R.choice(["int'(item)", "(item + 1)", "(item == %s)", "(item.index < 1 ? item : %s)", "(item * %s)", "3'(item)", "(item > %s ? 2'd1 : 2'd0)"])
    if "%s" in w: w = w % leaf()
    loopv.extend(sv); cat = c0
    return "(%s.%s() with (%s))" % (arr, m, w)

def aleaf():   # 배열이 든 잎
    k = R.randrange(17)
    if k >= 14: arr = "am" if k < 16 else "ra"; return "%s[%s]" % (arr, akey(arr))
    if loopv and k < 4: n, arr, _ = loopv[-1]; return R.choice(["%s[%s]" % (arr, n), n, "%s[%s]" % (arr, n), "(%s + 1)" % n])
    if k < 4: return "v[%s]" % index(3)
    if k < 5: return "v[%s][%s]" % (index(3), R.choice(["0", "1", "c[0]"]))
    if k < 7:
        e = R.choice(["c", "c[0]", "a[0]", "(c & 1)"]); t = R.choice(["a", "c"])
        if e in ("c",): clean.append("(int'(%s) inside {[0:1]})" % e)
        return "%s[%s]" % (t, e)
    if k < 9: return reduce_("v")
    if k < 10: return reduce_("dy")
    if k < 12: return "dy.size()"
    if k < 13:
        e = index("dy.size()"); return "dy[%s]" % e
    return "st[%s]" % index(4)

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
    if args.arr and k < 4: return aleaf()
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
    r = expr(d); divs.append("unsigned'(%s) != 0" % r)   # 캐스트의 피연산자는 문맥과 무관하게 계산되므로 unsigned'(r) != 0 으로 똑같이 검사할 수 있다
    return "(%s %s %s'(%s))" % (l, op, R.choice(["signed", "unsigned"]), r)

def power(d):   # 지수는 자기 폭으로 계산된다. 부호 있는 지수가 음수고 밑이 0이면 x다 (표 11-4)
    l = expr(d); k = R.randrange(6)
    if k < 2: return "(%s ** %s)" % (l, R.choice(["0", "1", "2", "3", "2'd2", "k2"]) if not cat else "2'd%d" % R.randrange(4))
    e = expr(d)
    if k == 2: divs.append(None); return "(%s ** %s)" % (l, e)
    if k == 3: return "(%s ** unsigned'(%s))" % (l, e)
    divs.append("!(unsigned'(%s) == 0 && signed'(%s) < 0)" % (l, e))   # 캐스트의 피연산자는 문맥과 무관하게 계산된다
    return "(%s'(%s) ** signed'(%s))" % (R.choice(["signed", "unsigned"]), l, e)

def expr(d):
    if d <= 0 or R.randrange(8) == 0: return leaf()
    k = R.randrange(27 if args.fn else 23)
    if k >= 23:   # 난수 인자의 호출 (18.5.12)
        f = R.randrange(4)
        if f == 0: return "f1(%s)" % expr(d - 1)
        if f == 1: return "f2(%s, %s)" % (expr(d - 1), expr(d - 1))
        if f == 2: return "m1(%s)" % expr(d - 1)
        return "$clog2(%s)" % expr(d - 1)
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
    if k == 19:   # 항이 넷 이상인 덧셈: 풀이기가 둘씩 묶어 더한다(왼쪽으로, 오른쪽으로, 섞어서 이은 것)
        ts = [expr(d - 2) for _ in range(R.randrange(4, 10))]; sh = R.randrange(3)
        if sh == 0: return "(%s)" % " + ".join(ts)
        e = ts[-1]
        for t in reversed(ts[:-1]): e = "(%s + %s)" % (t, e) if sh == 1 or R.randrange(2) else "(%s + %s)" % (e, t)
        return e
    if k == 20: return "(%s %s 4'b%s)" % (expr(d - 1), R.choice(["==?", "!=?"]), "".join(R.choice("01xz?") for _ in range(4)))   # 오른쪽의 x, z는 "아무 값"이다
    if k == 21: return power(d - 1)
    return "(%s %s %s)" % (expr(d - 1), R.choice(["==", "<", "!=", ">=", "&&", "||"]), expr(d - 1))

cstmts = []   # clean()의 본문. 반복 변수를 쓰는 조건은 같은 foreach로 감싼다
inexact = False

def flush(wrap=None):
    global inexact
    st = []
    for r in divs:
        if r is None: inexact = True
        else: st.append("if (%s) ; else return 0;" % r)
    st += ["if (%s) ; else return 0;" % c for c in clean]
    divs.clear(); clean.clear()
    if st: cstmts.append("foreach (%s[j]) begin %s end" % (wrap, " ".join(st)) if wrap else " ".join(st))

def sum_class(i, ty, w, n, k1, its):   # pair_class와 uq_class가 함께 쓰는 클래스 글: 제약 its를 걸고, 모든 값을 넣어 해의 수를 센 뒤 randomize()의 결과와 견준다
    print("class C%d;" % i)
    print("  rand bit [1:0] a; rand bit [1:0] c; rand %s u[%d]; int k1 = %d;" % (ty, n, k1))
    print("  constraint cc { %s }" % " ".join(c for c, _ in its))
    print("  function bit holds(); %s return 1; endfunction" % " ".join(c for _, c in its))
    print("  function void run();")
    print("    int n = 0, ok;")
    print("    for (int ia = 0; ia < 16; ia++) for (int iu = 0; iu < %d; iu++) begin a = ia; c = ia >> 2; foreach (u[p]) u[p] = iu >> (%d * p); if (holds()) n++; end" % (1 << (w * n), w))
    print("    if (n > 0) nsat++; else nunsat++;")
    print("    repeat (3) begin ok = randomize();")
    print("      if (ok != (n > 0)) begin fails++; $display(\"C%d: randomize=%%0d but %%0d solutions\", ok, n); break; end" % i)
    print("      if (ok && !holds()) begin fails++; $display(\"C%d: a=%%0d c=%%0d u=%%p does not hold\", a, c, u); break; end" % i)
    print("    end")
    print("  endfunction")
    print("endclass")

def must(e): return ("%s;" % e, "if (%s) ; else return 0;" % e)   # 늘 지킬 제약 하나: (제약 글, 절차 코드로 같은 검사)

def arr_items():   # 제약 항목들: (제약 글, 절차 코드로 같은 검사)
    out = []
    for _ in range(R.randrange(1, 4)):
        k = R.randrange(10)
        if k < 4:
            out.append(must(expr(args.depth))); flush()
        elif k < 7:
            arr = R.choice(["v", "v", "dy"]); loopv.append(("j", arr, "3" if arr == "v" else "dy.size()")); e = expr(max(1, args.depth - 1)); loopv.pop(); flush(arr)
            out.append(("foreach (%s[j]) (%s);" % (arr, e), "foreach (%s[j]) if (%s) ; else return 0;" % (arr, e)))
        elif k < 8:
            g = expr(1); flush(); arr = "v"; loopv.append(("j", arr, "3")); e = expr(1); loopv.pop(); flush(arr)
            out.append(("if (%s) { foreach (%s[j]) (%s); } else unique {a, c};" % (g, arr, e), "if (%s) begin foreach (%s[j]) if (%s) ; else return 0; end else if (a == c) return 0;" % (g, arr, e)))
        else:
            u = R.choice(["v", "dy", "a, c", "v, a", "v[0:1], c", "a, c, v[2]"])
            chk = {"v": "foreach (v[p]) foreach (v[q]) if (p != q && v[p] == v[q]) return 0;", "dy": "foreach (dy[p]) foreach (dy[q]) if (p != q && dy[p] == dy[q]) return 0;", "a, c": "if (a == c) return 0;",
                   "v, a": "foreach (v[p]) begin if (v[p] == a) return 0; foreach (v[q]) if (p != q && v[p] == v[q]) return 0; end", "v[0:1], c": "if (v[0] == v[1] || v[0] == c || v[1] == c) return 0;", "a, c, v[2]": "if (a == c || a == v[2] || c == v[2]) return 0;"}[u]
            out.append(("unique {%s};" % u, chk))
    return out

def arr_class(i):
    global inexact
    AMK[:] = R.sample(range(-2, 6), R.randrange(2, 5)); RAK[:] = R.sample(range(-4, 4), 2)
    while True:
        divs.clear(); clean.clear(); cstmts.clear(); inexact = False; its = arr_items(); txt = " ".join(c for c, _ in its)
        if any(n in txt for n in ("a", "c", "v", "dy", "ra")): break
    print("class C%d;" % i)
    print("  rand bit [1:0] a, c; rand bit [1:0] v[3]; rand bit dy[]; int am[int]; rand bit ra[bit signed [2:0]];")
    print("  function new(); %s ra[%d] = 0; ra[%d] = 0; endfunction" % (" ".join("am[%d] = %d;" % (k, R.randrange(-2, 5)) for k in AMK), RAK[0], RAK[1]))
    print("  int k1 = %d; bit [3:0] k2 = %d; bit signed [2:0] k3 = %d; logic [3:0] k4 = %d; int st[4] = '{%s};" % (R.randrange(-3, 12), R.randrange(16), R.randrange(8), R.randrange(16), ", ".join(str(R.randrange(-2, 5)) for _ in range(4))))
    print("  constraint sz { dy.size() <= 2; }")
    print("  constraint cc { %s }" % txt)
    print("  function bit holds(); %s return 1; endfunction" % " ".join(c for _, c in its))
    print("  function bit clean(); %sreturn %d; endfunction" % ("".join(c + " " for c in cstmts), not inexact))
    print("  function void run();")
    print("    int n = 0, nc = 0, ok;")
    print("    for (int ia = 0; ia < 4; ia++) for (int ic = 0; ic < 4; ic++) for (int iv = 0; iv < 64; iv++) for (int nd = 0; nd <= 2; nd++) for (int id = 0; id < (1 << nd); id++) for (int ir = 0; ir < 4; ir++) begin")
    print("      a = ia; c = ic; foreach (v[p]) v[p] = iv >> (2 * p); dy = new[nd]; foreach (dy[p]) dy[p] = id >> p; ra[%d] = ir[0]; ra[%d] = ir[1]; if (holds()) begin n++; nc += clean(); end end" % (RAK[0], RAK[1]))
    print("    if (nc > 0) nsat++; else if (n > 0) nxonly++; else nunsat++;")
    print("    repeat (3) begin ok = randomize();")
    print("      if (ok ? n == 0 : nc > 0) begin fails++; $display(\"C%d: randomize=%%0d but %%0d solutions (%%0d without x)\", ok, n, nc); break; end" % i)
    print("      if (ok && (!holds() || dy.size() > 2 || ra.num() != 2)) begin fails++; $display(\"C%d: a=%%0d c=%%0d v=%%p dy=%%p ra=%%p does not hold\", a, c, v, dy, ra); break; end" % i)
    print("    end")
    print("  endfunction")
    print("endclass")

def pair_class(i):   # 한 배열에 걸린 여러 합(nodeFirstMany): 자리 조건이 붙은 합, 전체의 합, 손으로 쓴 덧셈
    ty, w, sg = R.choice([("bit [1:0]", 2, 0), ("bit [1:0]", 2, 0), ("bit [2:0]", 3, 0), ("bit signed [2:0]", 3, 1), ("logic [1:0]", 2, 0)]); n = R.choice([5, 6, 6] if w == 2 else [4, 4, 5])
    lo = -(1 << (w - 1)) if sg else 0; hi = lo + (1 << w) - 1; k1 = R.randrange(-3, 12)
    def term():
        if args.prod: return R.choice(["int'(item)", "int'(item)", "int'(item)", "item", "longint'(item)", "(int'(item) + 1)", "-int'(item)", "(int'(item) - %d)" % R.randrange(1, 3)])   # item: 제 폭에서 잘리는 곱
        if args.aff:   # 항이 원소의 식(풀이기가 원소의 합과 상수로 나눠 편다, DESIGN.md "항이 원소의 식인 합"): 더하고 빼는 상수, 상수 배, 자리마다 다른 상수, 제 폭에서 잘려 도는 것
            x = R.choice(["int'(item)", "int'(item)", "item", "longint'(item)"]); c = R.randrange(1, 4); d = R.randrange(-3, 4)
            return R.choice(["%s - %d" % (x, c), "%s + %d" % (x, c), "%d - %s" % (d, x), "-%s" % x, "%d * %s" % (c, x), "%s * %d - %d" % (x, c, d), "%d + %d * %s" % (d, c, x),
                             "%s - item.index" % x, "(%s + 1) * %d" % (x, c), "-(%s - %d) + k1" % (x, d), "%s - %d'd1" % (x, w), "%s * %d'sd%d" % (x, w, R.randrange(1 << (w - 1)))])
        k = R.randrange(10)
        if k < 5: return "int'(item)"
        if k < 6: return "longint'(item)"
        if k < 8: return "item"                      # 제 폭 그대로: 합이 폭에서 잘려 돈다
        if k < 9: return "2 * int'(item)"            # 자리가 맞지 않는 항
        return "(int'(item) + 1)"
    def cond():
        k = R.randrange(9); j = R.randrange(0, n + 1)
        if k < 3: return "item.index < %d" % j
        if k < 5: return "item.index >= %d" % j
        if k < 6: return "item.index %% 2 == %d" % R.randrange(2)
        if k < 7: return "item.index != %d" % R.randrange(n)
        if k < 8: return "item.index == %d" % R.randrange(n)
        return "item.index inside {[%d:%d]}" % tuple(sorted(R.sample(range(n), 2)))
    def total():
        k = R.randrange(10); t = term()
        if args.prod:   # 곱(DESIGN.md "곱의 마디"): 자리 조건이 붙은 곱(빠진 원소는 1), 전체의 곱, 손으로 쓴 곱셈
            if k < 3: return "(u.product() with (%s ? %s : 1))" % (cond(), t)
            if k < 7: return "(u.product() with (%s))" % t
            if k < 9: return "u.product()"
            return "(%s)" % " * ".join("int'(u[%d])" % j for j in sorted(R.sample(range(n), R.randrange(2, n + 1))))
        if args.aff and k < 2:   # 조건의 두 갈래가 모두 원소의 식(갈래마다 원소가 겹치지 않는다. 풀이기는 계수가 같은 갈래를 한 트리로 모은다)
            return "(u.sum() with (%s ? %s : %s))" % (cond(), t, term() if k else "(%s ? %s : %s)" % (cond(), term(), term()))
        if args.aff and k < 3: k = 6
        if args.sub and k < 8:   # 뺄셈이 낀 긴 식(DESIGN.md "뺄셈이 낀 긴 식"): 더하고 빼는 항이 넷 이상, 괄호 안의 뺄셈, 단항 -, 제 폭에서 잘려 도는 항, 합·상수·난수 a가 낀 것
            def leaf():
                q = R.randrange(12); j = R.randrange(n)
                if q < 6: return "int'(u[%d])" % j
                if q < 7: return "u[%d]" % j
                if q < 8: return R.choice(["a", "k1", "%d" % R.randrange(-3, 4), "2 * int'(u[%d])" % j])
                if q < 9: return "(-int'(u[%d]))" % j
                if q < 10: return "u.sum() with (%s ? int'(item) : 0)" % cond()
                return "(%s %s %s)" % (leaf(), R.choice("+-"), leaf())
            if k < 2: e = " ".join("%s int'(u[%d])" % ("+-"[j % 2] if j else " -"[R.randrange(2)], j) for j in range(n)).strip()   # 번갈아 더하고 빼기
            elif k < 4: m = R.randrange(1, n); e = "%s - %s" % (" + ".join("int'(u[%d])" % j for j in range(m)), " - ".join("int'(u[%d])" % j for j in range(m, n)))   # 앞쪽은 더하고 뒤쪽은 빼기
            elif k < 5: m = R.randrange(1, n); e = "%s - (%s)" % (" + ".join("u[%d]" % j for j in range(m)), " + ".join("u[%d]" % j for j in range(m, n)))   # 제 폭에서 잘려 도는 차
            else: e = leaf() + "".join(" %s %s" % (R.choice("+--"), leaf()) for _ in range(R.randrange(3, 7)))
            return "(%s)" % e
        if k < 5: return "(u.sum() with (%s ? %s : 0))" % (cond(), t)
        if k < 6: return "(u.sum() with (%s ? 0 : %s))" % (cond(), t)
        if k < 8: return "(u.sum() with (%s))" % t
        if k < 9: return "u.sum()"
        return "(%s)" % " + ".join("int'(u[%d])" % j for j in sorted(R.sample(range(n), R.randrange(2, n + 1))))
    def rhs():
        k = R.randrange(8); m = R.randrange(1, n + 1)
        if args.prod and k < 5:   # 원소 몇 개의 곱(풀리기 쉽다)이나 그 둘레의 값
            v = 1
            for _ in range(m): v *= R.randrange(lo, hi + 1)
            return str(v + R.choice([0, 0, 0, 0, 1, -1, R.randrange(-4, 5)]))
        if k < 5: return str(R.choice([m * lo, m * hi, m * lo + 1, m * hi - 1, m * (lo + hi) // 2, m * (lo + hi) // 2, R.randrange(m * lo - 1, m * hi + 2), R.randrange(n * lo - 1, n * hi + 2)]))
        if k < 6: return "k1"
        if k < 7: return "(a + %d)" % R.randrange(n * lo, n * hi)
        return "%d'd%d" % (w, R.randrange(1 << w))
    def rel(): return "%s %s %s" % (total(), R.choice(["==", "==", "==", "<", "<=", ">", ">=", "!="]), rhs())
    def extra(): j, k = R.sample(range(n), 2); return R.choice(["u[%d] < u[%d]" % (j, k), "u[%d] == %d" % (j, R.randrange(lo, hi + 1)), "u[%d] != a" % j, "(u[%d] ^ u[%d]) == c" % (j, k)])
    its = [must(rel()) for _ in range(R.choice([2, 2, 2, 3]))]; k = R.randrange(8)
    if k < 2: a, b = sorted(R.sample(range(lo, hi + 1), 2)); its.append(("foreach (u[p]) u[p] inside {[%d:%d]};" % (a, b), "foreach (u[p]) if (u[p] < %d || u[p] > %d) return 0;" % (a, b)))
    elif k < 3: v = R.randrange(lo, hi + 1); its.append(("foreach (u[p]) u[p] != %d;" % v, "foreach (u[p]) if (u[p] == %d) return 0;" % v))
    elif k < 4: its.append(must(extra()))
    elif k < 5: its.append(must("%s || %s" % (rel(), extra())))
    R.shuffle(its)
    if args.sb:   # 순서만 정한다: 해의 집합은 그대로다(18.5.10). 순환은 만들지 않는다(늘어놓은 순서의 앞에서 뒤로만 건다. 배열 전체와 원소는 함께 쓰지 않는다)
        names = ["a", "c"] + (["u"] if R.randrange(2) else ["u[%d]" % j for j in R.sample(range(n), 2)]); R.shuffle(names)
        for _ in range(R.choice([1, 1, 2])): x, y = sorted(R.sample(range(len(names)), 2)); its.append(("solve %s before %s;" % (names[x], names[y]), ""))
    sum_class(i, ty, w, n, k1, its)

def uq_class(i):   # unique {u}와 u의 합(정렬된 쪽으로 푼다, DESIGN.md "unique와 합"): 조건 아래의 unique, 부호, with 절, 손으로 쓴 덧셈, 합과 무관한 제약
    ty, w, sg = R.choice([("bit [2:0]", 3, 0), ("bit [2:0]", 3, 0), ("bit signed [2:0]", 3, 1), ("bit [1:0]", 2, 0), ("logic [2:0]", 3, 0)]); n = R.choice([4, 4, 4, 5] if w == 3 else [4, 4, 5, 6])
    k1 = R.randrange(-3, 12); lo = -(1 << (w - 1)) if sg else 0; mn = sum(range(lo, lo + n)); mx = sum(range(lo + (1 << w) - n, lo + (1 << w)))
    if mn > mx: mn, mx = n * lo, n * (lo + (1 << w) - 1)   # 값의 가짓수보다 많다(해가 없다)
    def total():
        k = R.randrange(8)
        if k < 2: return "u.sum()"
        if k < 5: return "(u.sum() with (%s'(item)))" % R.choice(["int", "int", "longint", "shortint", "byte"])
        if k < 6: return "(u.sum() with (item + %d'd1))" % w
        if k < 7: return "(%s)" % " + ".join("int'(u[%d])" % j for j in R.sample(range(n), n))
        return "(%s)" % " + ".join("u[%d]" % j for j in range(n))
    def rhs():
        k = R.randrange(6)
        if k < 3: return str(R.choice([mn, mn, mn + 1, mn + 2, mx, mx - 1, mn - 1, mx + 1, (mn + mx) // 2, R.randrange(mn - 2, mx + 3)]))
        if k < 4: return "k1"
        if k < 5: return "(a + %d)" % R.randrange(mn - 1, mx)
        return "%d'd%d" % (w, R.randrange(1 << w))
    def rel(): return "%s %s %s" % (total(), R.choice(["==", "==", "==", "<", "<=", ">", ">=", "!="]), rhs())
    def extra(): j, k = R.sample(range(n), 2); return R.choice(["u[%d] < u[%d]" % (j, k), "u[%d] == %d" % (j, R.randrange(lo, lo + (1 << w))), "u[%d] != a" % j, "u[%d][0] == u[%d][1]" % (j, k), "(u[%d] ^ u[%d]) == c" % (j, k)])
    uchk = "foreach (u[p]) foreach (u[q]) if (p != q && u[p] == u[q]) return 0;"
    its = []; k = R.randrange(10)
    if k < 5: its.append(("unique {u};", uchk))
    elif k < 7: g = R.choice(["a < %d" % R.randrange(1, 4), "c[0]", "a != c"]); its.append(("if (%s) unique {u};" % g, "if (%s) begin %s end" % (g, uchk)))
    elif k < 8: g = "a[0]"; e = extra(); its.append(("if (%s) unique {u}; else %s;" % (g, e), "if (%s) begin %s end else if (%s) ; else return 0;" % (g, uchk, e)))
    elif k < 9: e = rel(); its.append(("(%s) -> unique {u};" % e, "if (%s) begin %s end" % (e, uchk)))
    else: its.append(("unique {u, a};", uchk + " foreach (u[p]) if (u[p] == a) return 0;"))
    for _ in range(R.randrange(1, 3)): its.append(must(rel()))
    if R.randrange(3) == 0: its.append(must(extra()))
    if R.randrange(6) == 0: its.append(must("%s || %s" % (rel(), extra())))
    R.shuffle(its)
    sum_class(i, ty, w, n, k1, its)

def soft_expr():   # 0으로 나누지 않는 식
    while True:
        divs.clear(); e = expr(args.depth)
        if not divs and any(n in e for n, _, _ in RAND): return e

def soft_class(i):
    hard = hard0 = soft_expr(); softs = [soft_expr() for _ in range(R.randrange(1, 4))]; extra = []; dis = None; names = [n for n, _, _ in RAND]
    if R.randrange(3) == 0:   # dist: 가중치가 0보다 큰 항목의 값만 나온다
        v = R.choice(["a", "c"]); top = 7 if v == "a" else 3; items = []; ins = []
        for _ in range(R.randrange(1, 4)):
            lo = R.randrange(0, top + 1); hi = R.randrange(lo, top + 1); w = R.choice([0, 1, 1, 2, 5, "k2"]); val = "[%d:%d]" % (lo, hi) if R.randrange(2) else str(lo)
            items.append("%s %s %s" % (val, R.choice([":=", ":/"]), w)); ins.append("(%s) > 0 && %s inside {%s}" % (w, v, val))
        extra.append("%s dist {%s};" % (v, ", ".join(items))); hard = "(%s) && (%s)" % (hard, " || ".join("(%s)" % x for x in ins))
    if R.randrange(3) == 0: x, y = R.sample(names, 2); extra.append("solve %s before %s;" % (x, y))
    if R.randrange(2) == 0:   # 이 자리 앞의 soft 가운데 그 변수를 쓴 것은 버린다. 바로 앞의 soft가 쓴 변수를 골라 버려지는 것이 있게 한다
        at = R.randrange(0, len(softs) + 1); dis = (at, R.choice([n for n in names if at == 0 or re.search(r"\b%s\b" % n, softs[at - 1])] or names))
    inwith = R.randrange(3) == 0 and not (dis and dis[0] == len(softs))
    live = [j for j, e in enumerate(softs) if not (dis and j < dis[0] and re.search(r"\b%s\b" % dis[1], e))]
    print("class C%d;" % i)
    for n, t, _ in RAND: print("  rand %s %s;" % (t, n))
    for n, t in STATE: print("  %s %s = %s;" % (t, n, R.randrange(-3, 12) if t == "int" else R.randrange(0, 16)))
    body = ["%s;" % hard0] + extra
    for j, e in enumerate(softs):
        if dis and dis[0] == j: body.append("disable soft %s;" % dis[1])
        if not (inwith and j == len(softs) - 1): body.append("soft %s;" % e)
    if dis and dis[0] == len(softs): body.append("disable soft %s;" % dis[1])
    print("  constraint cc { %s }" % " ".join(body))
    print("  function bit h(); if (%s) return 1; return 0; endfunction" % hard)
    for j, e in enumerate(softs): print("  function bit s%d(); if (%s) return 1; return 0; endfunction" % (j, e))
    print("  function bit kept(bit [%d:0] m); %sreturn 1; endfunction" % (len(softs), "".join("if (m[%d] && !s%d()) return 0; " % (j, j) for j in range(len(softs)))))
    print("  function void run();")
    print("    int n = 0, cnt, ok; bit [%d:0] m = 0, t;" % len(softs))
    print("    %s n += h(); end" % LOOP)
    for j in reversed(live): print("    t = m; t[%d] = 1; cnt = 0; %s if (h() && kept(t)) cnt++; end if (cnt > 0) m = t;" % (j, LOOP))
    print("    if (n > 0) nsat++; else nunsat++;")
    call = "randomize() with { soft %s; }" % softs[-1] if inwith else "randomize()"
    print("    repeat (3) begin ok = %s;" % call)
    print("      if (ok != (n > 0)) begin fails++; $display(\"C%d: randomize=%%0d but %%0d solutions\", ok, n); break; end" % i)
    print("      if (ok && !(h() && kept(m))) begin fails++; $display(\"C%d: a=%%0d b=%%0d c=%%0d d=%%0d h=%%0d soft %%b\", a, b, c, d, h(), m); break; end" % i)
    print("    end")
    print("  endfunction")
    print("endclass")

print("// tools/fuzz_cons.py --seed %d --n %d --depth %d%s" % (args.seed, args.n, args.depth, " --arr" if args.arr else " --uq" if args.uq else " --pair" + (" --aff" if args.aff else "") + (" --prod" if args.prod else "") + (" --sub" if args.sub else "") + (" --sb" if args.sb else "") if args.pair else " --soft" if args.soft else " --fn" if args.fn else ""))
print("int fails = 0, nsat = 0, nunsat = 0, nxonly = 0, nord = 0;")
if args.fn:
    print("function automatic int f1(int v); return v * 3 - 1; endfunction")
    print("function automatic bit [3:0] f2(bit [3:0] p, bit signed [2:0] q); if (p > 9) return q; return p ^ q; endfunction")
for i in range(args.n):
    if args.arr: arr_class(i); continue
    if args.uq: uq_class(i); continue
    if args.pair: pair_class(i); continue
    if args.soft: soft_class(i); continue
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
    if args.fn: print("  function int m1(bit [2:0] v); return v + k1; endfunction")
    print("  constraint cc { %s; }" % e)
    print("  function bit holds(); if (%s) return 1; return 0; endfunction" % e)
    exact = not xs and None not in divs
    print("  function bit clean(); %sreturn %d; endfunction" % ("".join("if (%s) ; else return 0; " % r for r in divs if r), exact))
    print("  function void run();")
    print("    int n = 0, nc = 0, ok;")
    print("    %s if (holds()) begin n++; nc += clean(); end end" % LOOP)
    print("    if (nc > 0) nsat++; else if (n > 0) nxonly++; else nunsat++;")
    print("    repeat (3) begin ok = randomize();")
    if args.fn: print("      if (!ok && nc > 0) begin nord++; continue; end")
    print("      if (ok ? n == 0 : nc > 0) begin fails++; $display(\"C%d: randomize=%%0d but %%0d solutions (%%0d without x)\", ok, n, nc); break; end" % i)
    print("      if (ok && !holds()) begin fails++; $display(\"C%d: a=%%0d b=%%0d c=%%0d d=%%0d does not hold\", a, b, c, d); break; end" % i)
    print("    end")
    print("  endfunction")
    print("endclass")
print("module fuzz;")
print("  initial begin")
for i in range(args.n): print("    begin C%d o = new; o.run(); end" % i)
print("    $display(\"fails=%0d (solvable %0d, unsolvable %0d, xonly %0d, ordered %0d)\", fails, nsat, nunsat, nxonly, nord);")
print("  end")
print("endmodule")
