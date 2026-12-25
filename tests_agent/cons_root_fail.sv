// 뿌리가 굳지 않은 큰 합의 실패와 거부: 닿을 수 없는 한계(가장 작은 합보다 작게, 가장 큰 합보다 크게), 빈 구간(아래 한계가 위 한계보다 크다),
// 구간 안에 풀 수 있는 합이 없는 것(짝수뿐인 원소에 홀수 하나만 든 구간), `randomize() with`로 더한 모순, x인 한계. 실패하면 값은 그대로 남고, 풀 수 있게 바꾸면 다시 풀린다.
class F;
  rand bit [7:0] a[256]; int lo, hi; bit even;
  constraint e { if (even) foreach (a[i]) a[i][0] == 0; }
  constraint c { a.sum() with (int'(item)) > lo; a.sum() with (int'(item)) < hi; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (even && a[i][0]) bad++; end return bad + !(s > lo && s < hi); endfunction
endclass
class X;
  rand bit [7:0] a[64]; logic [31:0] k;
  constraint c { a.sum() with (int'(item)) < k; }
endclass
module top;
  initial begin
    F f; X x; int bad, keep[256];
    f = new; bad = 0;
    f.lo = 1000; f.hi = 2000; if (!f.randomize() || f.check()) bad++;
    foreach (keep[i]) keep[i] = f.a[i];
    f.lo = -10; f.hi = 0; if (f.randomize()) bad++;                 // 합은 0 이상
    f.lo = 256 * 255; f.hi = 100000; if (f.randomize()) bad++;      // 가장 큰 합보다 커야 한다
    f.lo = 3000; f.hi = 3001; if (f.randomize()) bad++;             // 빈 구간
    f.lo = 3000; f.hi = 2000; if (f.randomize()) bad++;
    foreach (keep[i]) if (keep[i] != f.a[i]) bad++;
    f.lo = 256 * 255 - 1; f.hi = 100000; if (!f.randomize() || f.check()) bad++;
    f.lo = -10; f.hi = 1; if (!f.randomize() || f.check()) bad++;
    $display("unreachable limits %s", bad ? "FAIL" : "PASS");

    bad = 0; f.even = 1; f.lo = 4000; f.hi = 4010; if (!f.randomize() || f.check()) bad++;
    foreach (keep[i]) keep[i] = f.a[i];
    f.lo = 4000; f.hi = 4002; if (f.randomize()) bad++;             // 4001뿐인데 짝수의 합은 짝수다
    f.lo = 256 * 254; f.hi = 256 * 255 + 9; if (f.randomize()) bad++;
    foreach (keep[i]) if (keep[i] != f.a[i]) bad++;
    f.lo = 3999; f.hi = 4002; if (!f.randomize() || f.check()) bad++;
    f.lo = 256 * 254 - 1; f.hi = 256 * 255; if (!f.randomize() || f.check()) bad++;
    f.even = 0; f.lo = 4000; f.hi = 4002; if (!f.randomize() || f.check()) bad++;
    $display("parity %s", bad ? "FAIL" : "PASS");

    bad = 0; f.lo = 100; f.hi = 400;
    if (f.randomize() with { a[5] == 255; a[6] == 200; }) bad++;                      // 둘만으로 455
    if (!f.randomize() with { a[5] == 255; a[6] == 100; } || f.check() || f.a[5] != 255 || f.a[6] != 100) bad++;
    if (f.randomize() with { foreach (a[i]) a[i] >= 2; }) bad++;                      // 512 이상
    if (f.randomize() with { a.sum() with (int'(item)) > 400; }) bad++;
    if (!f.randomize() with { a.sum() with (int'(item)) > 397; } || f.check()) bad++;
    $display("with contradictions %s", bad ? "FAIL" : "PASS");

    x = new; bad = 0;
    x.k = 500; if (!x.randomize()) bad++;
    x.k = 32'bx; if (x.randomize()) bad++;
    x.k = 32'h0000_0x00; if (x.randomize()) bad++;
    x.k = 0; if (x.randomize()) bad++;
    x.k = 1; if (!x.randomize()) bad++; foreach (x.a[i]) if (x.a[i] != 0) bad++;
    $display("x and zero limits %s", bad ? "FAIL" : "PASS");
  end
endmodule
