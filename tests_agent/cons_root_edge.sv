// 뿌리가 굳지 않은 큰 합의 경계: 합이 가장 작은 값이나 가장 큰 값 하나로 몰리는 한계(`< 1`, `<= 0`, `>= 최대`, `> 최대 - 1`), 두 부등식 사이에 값이 하나뿐인 구간,
// 가장 작은 합 바로 위 한 칸과 두 칸, 음수 범위와 0을 걸친 범위의 부호 있는 합, 항 31·32·33개(준비하는 한도 32의 앞뒤), 한계가 합의 구간을 다 담아 아무것도 막지 않는 부등식.
class E;
  rand bit [7:0] a[200]; int lo, hi;
  constraint c { a.sum() with (int'(item)) >= lo; a.sum() with (int'(item)) <= hi; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class S;
  rand int a[150]; int lo, hi, k;
  constraint r { foreach (a[i]) a[i] inside {[lo:hi]}; }
  constraint c { a.sum() < k; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < lo || a[i] > hi) bad++; end return bad + !(s < k); endfunction
endclass
class N #(int N = 32);
  rand bit [3:0] a[N]; int k;
  constraint c { a.sum() with (int'(item)) > k; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
module top;
  initial begin
    E e; S s; N #(31) n31; N #(32) n32; N #(33) n33; int bad, v;
    e = new; bad = 0;
    e.lo = 0; e.hi = 0; if (!e.randomize() || e.sum() != 0) bad++;
    e.lo = -5; e.hi = 0; if (!e.randomize() || e.sum() != 0) bad++;
    e.lo = 200 * 255; e.hi = 200 * 255; if (!e.randomize() || e.sum() != 51000) bad++;
    e.lo = 200 * 255; e.hi = 2000000; if (!e.randomize() || e.sum() != 51000) bad++;
    $display("forced ends %s", bad ? "FAIL" : "PASS");

    bad = 0;
    e.lo = 0; e.hi = 1; repeat (20) begin if (!e.randomize()) bad++; v = e.sum(); if (v < 0 || v > 1) bad++; end   // 합이 1인 해가 200배 많다: 0이 나오는지는 묻지 않는다
    $display("one above the minimum %s", bad ? "FAIL" : "PASS");
    bad = 0; e.lo = 50999; e.hi = 60000; repeat (5) begin if (!e.randomize()) bad++; v = e.sum(); if (v < 50999 || v > 51000) bad++; end
    e.lo = 25000; e.hi = 25000; repeat (3) begin if (!e.randomize() || e.sum() != 25000) bad++; end
    e.lo = 24999; e.hi = 25001; repeat (3) begin if (!e.randomize()) bad++; v = e.sum(); if (v < 24999 || v > 25001) bad++; end
    $display("narrow windows %s", bad ? "FAIL" : "PASS");

    bad = 0; e.lo = -1000; e.hi = 1000000;   // 아무것도 막지 않는다: 합은 평균(25500) 둘레다
    repeat (5) begin if (!e.randomize()) bad++; v = e.sum(); if (v < 25500 - 6000 || v > 25500 + 6000) bad++; end
    $display("loose bounds %s", bad ? "FAIL" : "PASS");

    s = new; bad = 0;
    s.lo = -75; s.hi = -11; s.k = -150 * 75 + 1; if (!s.randomize() || s.check()) bad++;      // 가장 작은 합만 된다
    foreach (s.a[i]) if (s.a[i] != -75) bad++;
    s.k = -150 * 75 + 40; repeat (3) if (!s.randomize() || s.check()) bad++;
    s.k = -150 * 11 + 1; repeat (3) if (!s.randomize() || s.check()) bad++;                    // 아무것도 막지 않는다
    s.k = -5000; repeat (3) if (!s.randomize() || s.check()) bad++;
    $display("negative range %s", bad ? "FAIL" : "PASS");
    bad = 0; s.lo = -1000; s.hi = 1000;
    s.k = 0; repeat (3) if (!s.randomize() || s.check()) bad++;
    s.k = -100000; repeat (3) if (!s.randomize() || s.check()) bad++;
    s.k = 100000; repeat (3) if (!s.randomize() || s.check()) bad++;
    s.k = -150 * 1000 + 1; if (!s.randomize() || s.check()) bad++;
    s.k = 32'h7fffffff; if (!s.randomize() || s.check()) bad++;
    $display("range across zero %s", bad ? "FAIL" : "PASS");

    n31 = new; n32 = new; n33 = new; bad = 0;
    n31.k = 31 * 15 - 3; n32.k = 32 * 15 - 3; n33.k = 33 * 15 - 3;
    repeat (10) begin
      if (!n31.randomize() || n31.sum() <= n31.k) bad++;
      if (!n32.randomize() || n32.sum() <= n32.k) bad++;
      if (!n33.randomize() || n33.sum() <= n33.k) bad++;
    end
    n31.k = 31 * 15 - 1; n32.k = 32 * 15 - 1; n33.k = 33 * 15 - 1;
    if (!n31.randomize() || n31.sum() != 31 * 15) bad++;
    if (!n32.randomize() || n32.sum() != 32 * 15) bad++;
    if (!n33.randomize() || n33.sum() != 33 * 15) bad++;
    n31.k = -1; n32.k = -1; n33.k = -1;
    repeat (5) if (!n31.randomize() || !n32.randomize() || !n33.randomize()) bad++;
    $display("31, 32, 33 terms %s", bad ? "FAIL" : "PASS");
  end
endmodule
