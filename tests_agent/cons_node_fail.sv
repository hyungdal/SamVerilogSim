// 마디를 먼저 굳히는 풀이에서의 실패와 거부. 구간으로는 될 것 같지만 실제로는 풀 수 없는 합이 틀린 답을 내거나 값을 바꾸지 않는지,
// 풀 수 없는 호출 뒤에 같은 객체가 다시 풀리는지, 뿌리가 굳지 않은 합(부등식, 다른 난수 변수와 같은 합)과 solve-before가 있는 합(이 풀이를 쓰지 않는다)도 맞는지를 본다.
class Ev;   // 원소가 모두 짝수: 홀수 합은 없다
  rand bit [7:0] a[256]; int t;
  constraint e { foreach (a[i]) a[i][0] == 0; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] & 1) bad++; end return bad + (s != t); endfunction
endclass
class Pin;  // 몇 원소가 다른 제약으로 정해져 있다
  rand bit [7:0] a[200]; int t;
  constraint p { a[0] == 255; a[199] == 255; a[100] >= 250; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0; foreach (a[i]) s += a[i]; return (s != t) + (a[0] != 255) + (a[199] != 255) + (a[100] < 250); endfunction
endclass
class Open; // 뿌리가 굳지 않는 합
  rand bit [7:0] a[300]; rand bit [15:0] k; int lo, hi;
  constraint c { a.sum() with (int'(item)) > lo; a.sum() with (int'(item)) < hi; }
  constraint d { k == a.sum() with (16'(item)); }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class Ord;  // solve-before: 먼저 정할 변수의 순서를 지킨다
  rand bit [7:0] a[150]; rand bit [7:0] f; int t;
  constraint c { a.sum() with (int'(item)) == t; a[9] == f; solve f before a; }
endclass
module top;
  initial begin
    Ev e; Pin p; Open o; Ord d; int bad, keep, keep2, s, seen[int];
    e = new; bad = 0;
    e.t = 20000; if (!e.randomize() || e.check()) bad++;
    keep = e.a[5]; keep2 = e.a[250];
    e.t = 20001; if (e.randomize()) bad++;                    // 구간 [0, 65024] 안이지만 홀수
    if (e.a[5] != keep || e.a[250] != keep2 || e.t != 20001) bad++;
    e.t = 65024; if (!e.randomize() || e.check()) bad++;      // 모두 254
    e.t = 65026; if (e.randomize()) bad++;
    e.t = 2; if (!e.randomize() || e.check()) bad++;
    $display("parity %s", bad ? "FAIL" : "PASS");

    p = new; bad = 0;
    p.t = 760; if (!p.randomize() || p.check()) bad++;        // 255 + 255 + 250, 나머지는 0
    p.t = 759; if (p.randomize()) bad++;
    p.t = 51000; if (!p.randomize() || p.check()) bad++;      // 모두 255
    p.t = 51001; if (p.randomize()) bad++;
    p.t = 30000; if (!p.randomize() || p.check()) bad++;
    if (p.randomize() with { a[50] + a[51] == 600; }) bad++;  // 두 바이트의 합은 510까지
    if (!p.randomize() with { a[50] + a[51] == 510; } || p.check() || p.a[50] != 255 || p.a[51] != 255) bad++;
    $display("pinned elements %s", bad ? "FAIL" : "PASS");

    o = new; bad = 0;
    o.lo = 20000; o.hi = 20010;
    repeat (3) begin if (!o.randomize()) bad++; s = o.sum(); if (s <= 20000 || s >= 20010 || o.k != s) bad++; end
    o.lo = 76499; o.hi = 76501; if (!o.randomize() || o.sum() != 76500 || o.k != 16'(76500)) bad++;   // 모두 255. k는 16비트로 잘린 합
    o.lo = 76500; o.hi = 80000; if (o.randomize()) bad++;
    o.lo = -1; o.hi = 1; if (!o.randomize() || o.sum() != 0 || o.k != 0) bad++;
    $display("open root %s", bad ? "FAIL" : "PASS");

    d = new; bad = 0;
    repeat (12) begin
      d.t = 19000; if (!d.randomize()) bad++;
      s = 0; foreach (d.a[i]) s += d.a[i];
      if (s != 19000 || d.a[9] != d.f) bad++;
      seen[d.f / 64] = 1;
    end
    d.t = 38251; if (d.randomize()) bad++;
    $display("solve before %s", bad || seen.size() < 2 ? "FAIL" : "PASS");   // f는 0~255에서 고르게: 열두 번이 한 구간에만 몰리지 않는다
  end
endmodule
