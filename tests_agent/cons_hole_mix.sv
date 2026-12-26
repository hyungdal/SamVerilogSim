// 빈 곳이 있는 값 집합의 큰 합과 다른 기능의 조합: 합의 값이 열려 있는 제약(`sum() < k`, `inside`, `== 난수 변수`: 합의 값도 나올 수 있는 값에서 고른다),
// 원소마다 다른 값 집합(상태 배열), 나머지로 만든 빈 곳(`% 4 == 0`), `!=`로 뺀 값, 양 끝을 이은 제약, soft, `randomize() with`, `+`로 길게 이은 식, 큐.
class A;   // 합의 값이 열려 있다
  rand int a[200]; rand int y; int sel;
  constraint r { foreach (a[i]) a[i] inside {0, 1000}; }
  constraint c { sel == 0 -> a.sum() < 60000; sel == 1 -> a.sum() inside {[90500:93500]}; sel == 2 -> a.sum() == y; sel == 3 -> a.sum() > 190500; }
  constraint cy { y inside {[30000:170000]}; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
  function int check(); int bad = 0; foreach (a[i]) if (a[i] != 0 && a[i] != 1000) bad++; return bad; endfunction
endclass
class B;   // 원소마다 다른 집합, 나머지, !=
  rand int a[96]; int lo[96]; int t; int mode;
  constraint r { if (mode == 0) foreach (a[i]) a[i] inside {lo[i], [lo[i] + 50:lo[i] + 55]}; }
  constraint m { if (mode == 1) foreach (a[i]) { a[i] inside {[0:400]}; a[i] % 4 == 0; } }
  constraint n { if (mode == 2) foreach (a[i]) { a[i] inside {[0:9]}; a[i] != 3; a[i] != 4; a[i] != 5; } }
  constraint c { a.sum() == t; }
  function int check();
    int s = 0, bad = 0;
    foreach (a[i]) begin
      s += a[i];
      if (mode == 0 && !(a[i] inside {lo[i], [lo[i] + 50:lo[i] + 55]})) bad++;
      if (mode == 1 && (a[i] < 0 || a[i] > 400 || a[i] % 4)) bad++;
      if (mode == 2 && !(a[i] inside {[0:2], [6:9]})) bad++;
    end
    return bad + (s != t);
  endfunction
endclass
class C;   // 양 끝을 이은 제약, soft, with, 큐, 길게 이은 덧셈
  rand byte q[$]; rand int x0, x1, x2, x3, x4, x5; int t;
  constraint r { foreach (q[i]) q[i] inside {-100, [-3:3], 100}; }
  constraint e { q[0] < q[q.size() - 1]; }
  constraint s { soft q[5] == 100; }
  constraint c { q.sum() with (int'(item)) == t; }
  constraint p { x0 inside {7, 70, 700}; x1 inside {7, 70, 700}; x2 inside {7, 70, 700}; x3 inside {7, 70, 700}; x4 inside {7, 70, 700}; x5 inside {7, 70, 700}; x0 + x1 + x2 + x3 + x4 + x5 == 1554; }
  function int check();
    int sm = 0, bad = 0;
    foreach (q[i]) begin sm += q[i]; if (!(q[i] inside {-100, [-3:3], 100})) bad++; end
    if (q[0] >= q[q.size() - 1]) bad++;
    if (x0 + x1 + x2 + x3 + x4 + x5 != 1554) bad++;
    return bad + (sm != t);
  endfunction
endclass
module top;
  initial begin
    A a; B b; C c; int bad, s, seen;
    a = new; bad = 0; seen = 0;
    for (int i = 0; i < 4; i++) begin a.sel = 0; if (!a.randomize() || a.check()) bad++; s = a.sum(); if (s >= 60000 || s % 1000) bad++; end
    for (int i = 0; i < 4; i++) begin a.sel = 1; if (!a.randomize() || a.check()) bad++; s = a.sum(); if (!(s inside {91000, 92000, 93000})) bad++; else seen |= 1 << (s / 1000 - 91); end
    $display("open sum %s", bad ? "FAIL" : "PASS");
    bad = 0;
    for (int i = 0; i < 4; i++) begin a.sel = 2; if (!a.randomize() || a.check()) bad++; s = a.sum(); if (s != a.y || s < 30000 || s > 170000) bad++; end
    for (int i = 0; i < 3; i++) begin a.sel = 3; if (!a.randomize() || a.check()) bad++; s = a.sum(); if (s <= 190500) bad++; end
    $display("sum equals a variable %s", bad ? "FAIL" : "PASS");

    b = new; bad = 0;
    foreach (b.lo[i]) b.lo[i] = (i % 7) * 100 - 300;
    b.mode = 0;
    begin int base; base = 0; foreach (b.lo[i]) base += b.lo[i];
      b.t = base; if (!b.randomize() || b.check()) bad++;
      b.t = base + 96 * 55; if (!b.randomize() || b.check()) bad++;
      b.t = base + 48 * 52 + 3; if (!b.randomize() || b.check()) bad++;
      b.t = base + 30 * 50 + 17; if (!b.randomize() || b.check()) bad++; end
    $display("per-element sets %s", bad ? "FAIL" : "PASS");
    bad = 0; b.mode = 1;
    b.t = 20000; if (!b.randomize() || b.check()) bad++;
    b.t = 96 * 400; if (!b.randomize() || b.check()) bad++;
    b.t = 4; if (!b.randomize() || b.check()) bad++;
    b.t = 20002; if (b.randomize()) bad++;                 // 4의 배수의 합이 아니다
    $display("multiples of four %s", bad ? "FAIL" : "PASS");
    bad = 0; b.mode = 2;
    b.t = 96 * 4; if (!b.randomize() || b.check()) bad++;  // 평균이 빈 곳 한가운데다
    b.t = 96 * 9 - 1; if (!b.randomize() || b.check()) bad++;
    b.t = 3; if (!b.randomize() || b.check()) bad++;
    $display("values removed by != %s", bad ? "FAIL" : "PASS");

    c = new; bad = 0;
    for (int n = 40; n <= 160; n += 60) begin
      c.q.delete(); for (int i = 0; i < n; i++) c.q.push_back(0);
      c.t = 700; if (!c.randomize() || c.check() || c.q[5] != 100) bad++;
      c.t = -1203; if (!c.randomize() with { q[5] == -3; q[1] == 2; } || c.check() || c.q[5] != -3 || c.q[1] != 2) bad++;
      c.t = 0; if (!c.randomize() || c.check()) bad++;
    end
    $display("queue, soft, with %s", bad ? "FAIL" : "PASS");
  end
endmodule
