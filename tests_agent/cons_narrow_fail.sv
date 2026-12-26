// 실패와 거부. 좁힌 합의 구간 바로 밖의 목표, 부호가 반대인 목표, 홀짝이 안 맞는 목표, `randomize() with`로 더한 모순, x인 목표, 상수와의 견주기끼리 어긋나는 제약.
// 실패하면 0을 돌려주고 값이 그대로 남으며, 풀 수 있게 바꾸면 다시 풀린다.
class R;
  rand int a[80]; int t; rand bit signed [7:0] x; rand bit [7:0] u; int lo, hi; int unsigned ulo = 0, uhi = 255;
  constraint r { foreach (a[i]) a[i] inside {[-11:13]}; }
  constraint c { a.sum() == t; }
  constraint cx { x > lo; x < hi; u >= ulo; u <= uhi; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -11 || a[i] > 13) bad++; end return bad + (s != t) + (x <= lo) + (x >= hi); endfunction
endclass
class Odd;   // 홀수뿐인 원소 64개의 합은 짝수다
  rand int a[64]; int t;
  constraint r { foreach (a[i]) { a[i] inside {[-9:9]}; a[i][0] == 1; } }
  constraint c { a.sum() == t; }
endclass
module top;
  R p; Odd o;
  initial begin
    int bad, keep[80], kx; logic [31:0] xt;
    p = new; p.lo = -3; p.hi = 3; bad = 0;
    p.t = 100; if (!p.randomize() || p.check()) bad++;
    foreach (keep[i]) keep[i] = p.a[i]; kx = p.x;
    p.t = 13 * 80 + 1; if (p.randomize()) bad++;
    p.t = -11 * 80 - 1; if (p.randomize()) bad++;
    p.t = 2000000000; if (p.randomize()) bad++;
    p.t = -2147483647 - 1; if (p.randomize()) bad++;
    foreach (keep[i]) if (keep[i] != p.a[i]) bad++; if (kx != p.x) bad++;
    $display("target outside the interval %s", bad ? "FAIL" : "PASS"); bad = 0;
    p.t = 13 * 80; if (!p.randomize() || p.check()) bad++;
    p.t = -11 * 80; if (!p.randomize() || p.check()) bad++;
    $display("one step inside %s", bad ? "FAIL" : "PASS"); bad = 0;

    p.t = 0;
    if (p.randomize() with { a[3] > 13; }) bad++;
    if (p.randomize() with { a[3] == 13; a[4] == -12; }) bad++;
    if (p.randomize() with { foreach (a[i]) a[i] > 0; }) bad++;
    if (!p.randomize() with { foreach (a[i]) if (i < 40) a[i] > 0; } || p.check()) bad++;
    for (int i = 0; i < 40; i++) if (p.a[i] <= 0) bad++;
    $display("contradiction added by with %s", bad ? "FAIL" : "PASS"); bad = 0;

    foreach (keep[i]) keep[i] = p.a[i];
    p.lo = 3; p.hi = 4; if (p.randomize()) bad++;            // 3 < x < 4
    p.lo = 127; p.hi = 300; if (p.randomize()) bad++;        // 8비트 부호 있는 x는 127보다 클 수 없다
    p.lo = -400; p.hi = -128; if (p.randomize()) bad++;      // -128보다 작을 수도 없다
    p.lo = -3; p.hi = 3; p.ulo = 256; p.uhi = 1000; if (p.randomize()) bad++;       // u는 255까지다
    p.ulo = 7; p.uhi = 6; if (p.randomize()) bad++;
    foreach (keep[i]) if (keep[i] != p.a[i]) bad++;
    p.lo = 126; p.hi = 128; p.ulo = 254; p.uhi = 32'hffff_ffff; if (!p.randomize() || p.x != 127 || p.u < 254) bad++;
    p.lo = -129; p.hi = -127; p.ulo = 0; p.uhi = 0; if (!p.randomize() || p.x != -128 || p.u != 0) bad++;
    p.cx.constraint_mode(0);
    if (!p.randomize() with { x > -129; x < -127; } || p.x != -128) bad++;
    $display("constants that cannot hold %s", bad ? "FAIL" : "PASS"); bad = 0;

    xt = 32'bx; xt[7:0] = 8'd5;
    if (p.randomize() with { a.sum() == xt; }) bad++;
    p.cx.constraint_mode(1); p.lo = -3; p.hi = 3; p.t = 5; if (!p.randomize() || p.check()) bad++;
    $display("x target, then solvable %s", bad ? "FAIL" : "PASS"); bad = 0;

    o = new;
    o.t = 31; if (o.randomize()) bad++;
    o.t = 30; if (!o.randomize()) bad++; begin int s = 0; foreach (o.a[i]) begin s += o.a[i]; if (!(o.a[i] % 2)) bad++; end if (s != 30) bad++; end
    o.t = -9 * 64; if (!o.randomize()) bad++;
    o.t = -9 * 64 - 2; if (o.randomize()) bad++;
    $display("parity %s", bad ? "FAIL" : "PASS");
  end
endmodule
