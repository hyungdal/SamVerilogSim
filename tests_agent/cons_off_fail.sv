// 0에서 시작하지 않는 큰 합의 실패와 거부: 구간 바로 밖의 합, 구간 안이지만 풀 수 없는 합(원소가 모두 홀수인데 원소 수와 홀짝이 다른 합,
// 다른 제약으로 정해진 원소 때문에 모자라는 합), `randomize() with`로 더한 모순, x인 목표. 실패하면 값은 그대로 남고, 풀 수 있게 바꾸면 다시 풀린다.
class F;
  rand int a[120]; int t; bit odd;
  constraint r { foreach (a[i]) a[i] inside {[-75:-11]}; }
  constraint o { if (odd) foreach (a[i]) a[i][0] == 1; }
  constraint c { a.sum() == t; }
  function int check();
    int s = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (a[i] < -75 || a[i] > -11 || (odd && !a[i][0])) bad++; end
    return bad + (s != t);
  endfunction
endclass
class X;
  rand int a[64]; logic [31:0] t;
  constraint r { foreach (a[i]) a[i] inside {[100:200]}; }
  constraint c { a.sum() == t; }
endclass
module top;
  initial begin
    F f; X x; int bad, keep[120];
    f = new; bad = 0;
    f.t = -5000; if (!f.randomize() || f.check()) bad++;
    foreach (keep[i]) keep[i] = f.a[i];
    f.t = -120 * 75 - 1; if (f.randomize()) bad++;
    f.t = -120 * 11 + 1; if (f.randomize()) bad++;
    f.t = 5000; if (f.randomize()) bad++;          // 부호가 반대
    f.t = 0; if (f.randomize()) bad++;
    foreach (keep[i]) if (keep[i] != f.a[i]) bad++;
    $display("outside the range %s", bad ? "FAIL" : "PASS");

    bad = 0; f.odd = 1;
    f.t = -5001; if (f.randomize()) bad++;         // 홀수 120개의 합은 짝수다
    foreach (keep[i]) if (keep[i] != f.a[i]) bad++;
    f.t = -5002; if (!f.randomize() || f.check()) bad++;
    f.t = -120 * 75; if (!f.randomize() || f.check()) bad++;
    f.t = -120 * 11; if (!f.randomize() || f.check()) bad++;
    f.t = -120 * 11 - 1; if (f.randomize()) bad++;
    f.odd = 0; if (!f.randomize() || f.check()) bad++;
    $display("parity %s", bad ? "FAIL" : "PASS");

    bad = 0; f.t = -120 * 11 - 10;   // 한 원소가 10보다 많이 내려가면 안 된다
    if (f.randomize() with { a[7] == -30; }) bad++;
    if (!f.randomize() with { a[7] == -21; } || f.check() || f.a[7] != -21) bad++;
    if (f.randomize() with { a[7] == -10; }) bad++;                  // 범위 밖
    if (f.randomize() with { a[3] + a[4] == -100; }) bad++;          // 둘이 78을 가져간다
    if (!f.randomize() with { a[3] + a[4] == -32; } || f.check() || f.a[3] + f.a[4] != -32) bad++;
    if (f.randomize() with { foreach (a[i]) a[i] < -11; }) bad++;    // 모두 -12 이하면 합이 너무 작다
    $display("with contradictions %s", bad ? "FAIL" : "PASS");

    x = new; bad = 0;
    x.t = 9000; if (!x.randomize()) bad++;
    foreach (keep[i]) if (i < 64) keep[i] = x.a[i];
    x.t = 'x; if (x.randomize()) bad++;
    x.t = 32'h0000_2xxx; if (x.randomize()) bad++;
    foreach (x.a[i]) if (keep[i] != x.a[i]) bad++;
    x.t = 6400; if (!x.randomize()) bad++;
    foreach (x.a[i]) if (x.a[i] != 100) bad++;
    $display("x target %s", bad ? "FAIL" : "PASS");
  end
endmodule
