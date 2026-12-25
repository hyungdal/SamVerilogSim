// 큰 배열의 sum() 제약과 다른 기능의 조합: 원소마다의 범위, 두 배열의 합 사이의 관계, soft, dist, solve-before, 함의 안의 합, unique, 2차원 배열.
class Rng;    // 원소마다 범위가 있다: 0으로만 채울 수 없다
  rand byte unsigned a[130];
  constraint r { foreach (a[i]) a[i] inside {[1:10]}; }
  constraint s { a.sum() with (int'(item)) == 4 * 130; }
  function bit ok(); int t; t = 0; foreach (a[i]) begin t += a[i]; if (a[i] < 1 || a[i] > 10) return 0; end return t == 520; endfunction
endclass

class Two;    // 두 합이 서로 묶인다
  rand byte unsigned a[90], b[70];
  constraint c { a.sum() with (int'(item)) == b.sum() with (int'(item)) + 7; a.sum() with (int'(item)) inside {[2000:3000]}; }
  function bit ok(); int s, t; s = 0; t = 0; foreach (a[i]) s += a[i]; foreach (b[i]) t += b[i]; return s == t + 7 && s >= 2000 && s <= 3000; endfunction
endclass

class Soft;   // soft는 지킬 수 있을 때만: 모두 5면 합이 500이라 합 제약과 함께는 다 지킬 수 없다
  rand byte unsigned a[100];
  int k;
  constraint s { a.sum() with (int'(item)) == k; }
  constraint p { foreach (a[i]) soft a[i] == 5; }
  function int tot(); int t; t = 0; foreach (a[i]) t += a[i]; return t; endfunction
  function int fives(); int n; n = 0; foreach (a[i]) n += a[i] == 5; return n; endfunction
endclass

class Dist;   // dist로 고른 목표를 합이 따른다. solve-before로 목표를 먼저 정한다
  rand int unsigned k;
  rand bit [3:0] a[80];
  constraint d { k dist {40 := 1, 400 := 1, 5000 := 0}; }
  constraint s { a.sum() with (int'(item)) == k; solve k before a; }
  function bit ok(); int t; t = 0; foreach (a[i]) t += a[i]; return t == k && (k == 40 || k == 400); endfunction
endclass

class Impl;   // 함의 안의 합: 조건이 참일 때만 건다
  rand bit big;
  rand byte unsigned a[66];
  constraint c { big -> a.sum() with (int'(item)) > 16000; !big -> a.sum() with (int'(item)) < 50; }
  function bit ok(); int t; t = 0; foreach (a[i]) t += a[i]; return big ? t > 16000 : t < 50; endfunction
endclass

class Uniq;   // 서로 다른 값 40개의 합(가장 작은 합 780과 가장 큰 합 4300 사이)
  rand bit [6:0] a[40];
  constraint c { unique {a}; a.sum() with (int'(item)) == 2500; }
  function bit ok();
    int t; bit seen[128]; t = 0;
    foreach (a[i]) begin if (seen[a[i]]) return 0; seen[a[i]] = 1; t += a[i]; end
    return t == 2500;
  endfunction
endclass

class Grid;   // 행마다, 그리고 전체의 합
  rand bit [4:0] g[12][11];
  constraint rows { foreach (g[i]) g[i].sum() with (int'(item)) == 30 + i; }
  constraint col0 { g.sum() with (int'(item[0])) == 100; }
  function bit ok();
    int c; c = 0;
    foreach (g[i]) begin int t; t = 0; foreach (g[i][j]) t += g[i][j]; if (t != 30 + i) return 0; c += g[i][0]; end
    return c == 100;
  endfunction
endclass

module top;
  initial begin
    Rng r; Two t; Soft s; Dist d; Impl m; Uniq u; Grid g; int bad, lo, hi;
    r = new; bad = 0; repeat (3) if (!r.randomize() || !r.ok()) bad++;
    $display("ranges %s", bad ? "FAIL" : "PASS");
    t = new; bad = 0; repeat (3) if (!t.randomize() || !t.ok()) bad++;
    $display("two sums %s", bad ? "FAIL" : "PASS");

    s = new; bad = 0;
    s.k = 500; if (!s.randomize() || s.tot() != 500 || s.fives() != 100) bad++;   // 모두 지킬 수 있다
    s.k = 501; if (!s.randomize() || s.tot() != 501 || s.fives() != 99) bad++;    // 하나만 버리면 된다
    s.k = 0;   if (!s.randomize() || s.tot() != 0 || s.fives() != 0) bad++;       // 하나도 못 지킨다
    $display("soft %s", bad ? "FAIL" : "PASS");

    d = new; bad = 0; lo = 0; hi = 0;
    repeat (30) begin if (!d.randomize() || !d.ok()) bad++; if (d.k == 40) lo++; else hi++; end
    $display("dist and solve-before %s", bad || !lo || !hi ? "FAIL" : "PASS");

    m = new; bad = 0; lo = 0; hi = 0;
    repeat (12) begin if (!m.randomize() || !m.ok()) bad++; if (m.big) hi++; else lo++; end
    if (!m.randomize() with { big == 1; } || !m.ok() || !m.big) bad++;
    if (!m.randomize() with { big == 0; } || !m.ok() || m.big) bad++;
    $display("implication %s", bad ? "FAIL" : "PASS");

    u = new; bad = 0; repeat (2) if (!u.randomize() || !u.ok()) bad++;
    $display("unique %s", bad ? "FAIL" : "PASS");
    g = new; bad = 0; repeat (2) if (!g.randomize() || !g.ok()) bad++;
    $display("grid %s", bad ? "FAIL" : "PASS");
  end
endmodule
