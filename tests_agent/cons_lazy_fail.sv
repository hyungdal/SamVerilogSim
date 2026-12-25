// 확인을 미루는 값 고르기의 실패와 막다른 길: 풀 수 없는 사슬은 실패하고 값을 그대로 둔다. 전파로는 드러나지 않는 막다른 값을 고른 호출은 미루지 않고 다시 풀어 답을 낸다.
// 덧셈·곱셈·나눗셈이 든 묶음은 처음부터 미루지 않는다(전파가 한쪽에서 다른 쪽으로 다 따라가지 못한다).
class Chain #(int N = 300);
  rand int a[N]; int lo, hi; bit strict;
  constraint c { foreach (a[i]) { a[i] >= lo; a[i] <= hi; if (i > 0) { if (strict) a[i] > a[i-1]; else a[i] >= a[i-1]; } } }
  function int bad(); int n = 0;
    foreach (a[i]) begin if (a[i] < lo || a[i] > hi) n++; if (i > 0 && (strict ? a[i] <= a[i-1] : a[i] < a[i-1])) n++; end
    return n; endfunction
endclass

class Cross #(int N = 120);    // 두 사슬이 반대 방향으로 엇갈려 묶인다: a는 올라가고 b는 내려가며 a[i] <= b[i]
  rand int a[N], b[N]; int top;
  constraint c { foreach (a[i]) { a[i] >= 0; b[i] <= top; a[i] <= b[i]; if (i > 0) { a[i] > a[i-1]; b[i] < b[i-1]; } } }
  function int bad(); int n = 0;
    foreach (a[i]) begin if (a[i] < 0 || b[i] > top || a[i] > b[i]) n++; if (i > 0 && (a[i] <= a[i-1] || b[i] >= b[i-1])) n++; end
    return n; endfunction
endclass

class Pigeon #(int N = 33);    // 5비트 값 N개가 모두 달라야 한다
  rand bit [4:0] a[N];
  constraint c { unique {a}; }
  function int bad(); int seen[int]; foreach (a[i]) seen[a[i]] = 1; return seen.num() != N; endfunction
endclass

class Sum #(int N = 30);       // 사슬에 차이의 한계가 걸렸다: 뺄셈이 든 묶음
  rand int a[N]; int gap;
  constraint c { foreach (a[i]) { a[i] inside {[0:100000]}; if (i > 0) { a[i] >= a[i-1]; a[i] - a[i-1] <= gap; } } a[N-1] - a[0] >= gap * (N - 2); }
  function int bad(); int n = 0;
    foreach (a[i]) begin if (a[i] < 0 || a[i] > 100000) n++; if (i > 0 && (a[i] < a[i-1] || a[i] - a[i-1] > gap)) n++; end
    if (a[N-1] - a[0] < gap * (N - 2)) n++;
    return n; endfunction
endclass

class Div #(int N = 40);       // 나눗셈과 곱셈이 사슬의 원소에 걸렸다
  rand int unsigned a[N]; rand int unsigned d;
  constraint c { d inside {[3:9]}; foreach (a[i]) { a[i] < 100000; a[i] % d == 1; if (i > 0) a[i] >= a[i-1]; } a[N-1] == a[0] * 3 - 2; a[0] > 1; }
  function int bad(); int n = 0; if (d < 3 || d > 9) n++;
    foreach (a[i]) begin if (a[i] >= 100000 || a[i] % d != 1) n++; if (i > 0 && a[i] < a[i-1]) n++; end
    if (a[N-1] != a[0] * 3 - 2 || a[0] < 2) n++;
    return n; endfunction
endclass

module top;
  initial begin
    Chain #(300) c; Cross #(120) x; Pigeon #(33) p; Pigeon #(32) p2; Sum #(30) s; Div #(40) d; int bad, fails, kept, old[];
    c = new; bad = 0; fails = 0; kept = 1;
    c.lo = -1000000000; c.hi = 1000000000; if (!c.randomize()) bad++; bad += c.bad();
    old = new[300]; foreach (c.a[i]) old[i] = c.a[i];
    c.lo = 5; c.hi = 4; if (!c.randomize()) fails++;                              // 범위가 비었다
    c.lo = 0; c.hi = 298; c.strict = 1; if (!c.randomize()) fails++;              // 300개가 엄격히 올라가려면 값이 300개 있어야 한다
    foreach (c.a[i]) if (c.a[i] != old[i]) kept = 0;                              // 실패한 호출은 값을 바꾸지 않는다
    c.hi = 299; if (!c.randomize()) bad++; bad += c.bad(); foreach (c.a[i]) if (c.a[i] != i) bad++;   // 꼭 맞는 자리: 해가 하나
    c.hi = 340; repeat (3) begin if (!c.randomize()) bad++; bad += c.bad(); end   // 빠듯한 자리: 막다른 값이 흔하다
    c.lo = -2000000000; c.hi = 2000000000; repeat (3) begin if (!c.randomize()) bad++; bad += c.bad(); end
    c.strict = 0; c.lo = 7; c.hi = 7; if (!c.randomize()) bad++; bad += c.bad();
    $display("chain: bad=%0d fails=%0d kept=%0d", bad, fails, kept);

    x = new; bad = 0; fails = 0;
    x.top = 1000000; repeat (2) begin if (!x.randomize()) bad++; bad += x.bad(); end
    x.top = 238; repeat (2) begin if (!x.randomize()) bad++; bad += x.bad(); end   // a[119] >= 119, b[119] <= 238 - 119: 꼭 맞는다
    x.top = 237; if (!x.randomize()) fails++;
    $display("cross: bad=%0d fails=%0d", bad, fails);

    p = new; p2 = new; bad = 0; fails = 0;
    if (!p.randomize()) fails++;
    repeat (2) begin if (!p2.randomize()) bad++; bad += p2.bad(); end
    $display("pigeon: bad=%0d fails=%0d", bad, fails);

    s = new; bad = 0; fails = 0;
    s.gap = 50; repeat (2) begin if (!s.randomize()) bad++; bad += s.bad(); end
    s.gap = 3448; repeat (2) begin if (!s.randomize()) bad++; bad += s.bad(); end   // 29 * 3448 = 99992 <= 100000
    s.gap = 3600; if (!s.randomize()) fails++;                                      // 28 * 3600 > 100000
    $display("sum: bad=%0d fails=%0d", bad, fails);

    d = new; bad = 0;
    repeat (2) begin if (!d.randomize()) bad++; bad += d.bad(); end
    $display("div: bad=%0d", bad);
  end
endmodule
