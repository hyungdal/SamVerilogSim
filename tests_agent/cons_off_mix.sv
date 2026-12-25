// 0에서 시작하지 않는 큰 합과 다른 기능의 조합: 원소마다 다른 범위(상태 배열의 한계), 좁은 원소를 넓혀 더한 합(부호 있는 것, 없는 것),
// 원소가 아닌 식(`item + 100`)의 합, 양 끝만 이어진 배열, 가운데가 빈 값 집합, soft, `randomize() with`, 같은 배열의 두 합(앞 절반과 전체).
class V;   // 원소마다 범위가 다르다: lo[i] ~ lo[i] + 50
  rand int a[200]; int lo[200]; int t;
  constraint r { foreach (a[i]) { a[i] >= lo[i]; a[i] <= lo[i] + 50; } }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < lo[i] || a[i] > lo[i] + 50) bad++; end return bad + (s != t); endfunction
endclass
class B;   // 부호 있는 바이트(-100~-20)와 부호 없는 바이트(100~250)를 int로 넓혀 더한다
  rand byte s[150]; rand bit [7:0] u[150]; int ts, tu;
  constraint r { foreach (s[i]) s[i] inside {[-100:-20]}; foreach (u[i]) u[i] inside {[100:250]}; }
  constraint c { s.sum() with (int'(item)) == ts; u.sum() with (int'(item)) == tu; }
  function int check(); int x = 0, y = 0, bad = 0; foreach (s[i]) begin x += s[i]; y += u[i]; if (s[i] < -100 || s[i] > -20 || u[i] < 100 || u[i] > 250) bad++; end return bad + (x != ts) + (y != tu); endfunction
endclass
class E;   // 원소가 아닌 식의 합
  rand bit [7:0] a[100]; int t1;
  constraint c { a.sum() with (int'(item) + 100) == t1; }
  function int check(); int x = 0; foreach (a[i]) x += a[i] + 100; return x != t1; endfunction
endclass
class K;   // 양 끝만 이어진 배열, 가운데가 빈 값 집합, soft
  rand int a[128]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-40:-30], [30:40]}; a[0] < a[127]; }
  constraint s { soft a[5] == 35; soft a[6] == 0; }
  constraint c { a.sum() == t; }
  function int check(); int x = 0, bad = 0; foreach (a[i]) begin x += a[i]; if (!(a[i] inside {[-40:-30], [30:40]})) bad++; end return bad + (x != t) + !(a[0] < a[127]); endfunction
endclass
class H;   // 앞 절반의 합과 전체의 합
  rand int a[160]; int t, th;
  constraint r { foreach (a[i]) a[i] inside {[3:60]}; }
  constraint c { a.sum() == t; a.sum() with (item.index < 80 ? item : 0) == th; }
  function int check(); int x = 0, y = 0, bad = 0; foreach (a[i]) begin x += a[i]; if (i < 80) y += a[i]; if (a[i] < 3 || a[i] > 60) bad++; end return bad + (x != t) + (y != th); endfunction
endclass
module top;
  initial begin
    V v; B b; E e; K k; H h; int bad, base;
    v = new; bad = 0; base = 0;
    foreach (v.lo[i]) begin v.lo[i] = (i % 7 - 3) * 1000 + i; base += v.lo[i]; end
    v.t = base; if (!v.randomize() || v.check()) bad++;
    v.t = base + 200 * 50; if (!v.randomize() || v.check()) bad++;
    v.t = base + 4321; if (!v.randomize() || v.check()) bad++;
    v.t = base + 9999; if (!v.randomize() || v.check()) bad++;
    v.t = base - 1; if (v.randomize()) bad++;
    v.t = base + 10001; if (v.randomize()) bad++;
    $display("per-element ranges %s", bad ? "FAIL" : "PASS");

    b = new; bad = 0;
    b.ts = -9000; b.tu = 26000; if (!b.randomize() || b.check()) bad++;
    b.ts = -15000; b.tu = 15000; if (!b.randomize() || b.check()) bad++;
    b.ts = -3000; b.tu = 37500; if (!b.randomize() || b.check()) bad++;
    b.ts = -2999; b.tu = 30000; if (b.randomize()) bad++;
    b.ts = -5000; b.tu = 14999; if (b.randomize()) bad++;
    $display("widened bytes %s", bad ? "FAIL" : "PASS");

    e = new; bad = 0;
    e.t1 = 10000; if (!e.randomize() || e.check()) bad++;   // 모두 0
    e.t1 = 35500; if (!e.randomize() || e.check()) bad++;   // 모두 255
    e.t1 = 20123; if (!e.randomize() || e.check()) bad++;
    e.t1 = 10001; if (!e.randomize() || e.check()) bad++;
    e.t1 = 9999; if (e.randomize()) bad++;
    e.t1 = 35501; if (e.randomize()) bad++;
    $display("expression terms %s", bad ? "FAIL" : "PASS");

    k = new; bad = 0;
    k.t = 0; if (!k.randomize() || k.check()) bad++;
    if (k.a[5] != 35) bad++;                                              // 지킬 수 있는 soft는 지킨다
    k.t = 128 * 40; if (k.randomize()) bad++;                             // 모두 40이면 a[0] < a[127]이 안 된다
    k.t = 128 * 40 - 1; if (!k.randomize() || k.check() || k.a[0] != 39) bad++;   // a[0]만 39
    k.t = -4000; if (!k.randomize() || k.check()) bad++;
    k.t = 700; if (!k.randomize() with { a[100] == -33; a[101] == 33; } || k.check() || k.a[100] != -33) bad++;
    $display("linked ends, holes, soft %s", bad ? "FAIL" : "PASS");

    h = new; bad = 0;
    h.t = 5000; h.th = 2500; if (!h.randomize() || h.check()) bad++;
    h.t = 5000; h.th = 240; if (!h.randomize() || h.check()) bad++;       // 앞 절반은 모두 3, 뒤 절반은 4760(모두 60이면 4800)
    h.t = 5041; h.th = 240; if (h.randomize()) bad++;                     // 뒤 절반이 4801이어야 한다
    h.t = 480; h.th = 240; if (!h.randomize() || h.check()) bad++;
    $display("two sums %s", bad ? "FAIL" : "PASS");
  end
endmodule
