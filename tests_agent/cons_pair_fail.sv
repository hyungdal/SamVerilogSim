// 한 배열에 걸린 두 합이 함께는 풀리지 않는 경우: 앞쪽 합이 전체보다 크다, 남는 몫이 뒤쪽 원소로는 너무 크거나 작다, 앞쪽 합이 제 범위 밖이다,
// 값이 열린 앞쪽 합의 한계가 전체와 어긋난다, `randomize() with`로 더한 모순, 세 합의 차가 어긋난다. 실패하면 값이 그대로 남고, 풀 수 있게 바꾸면 다시 풀린다.
class F;
  rand int a[300]; int h, t, lim;
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint p { a.sum() with (item.index < 150 ? item : 0) == h; }
  constraint q { a.sum() with (item.index < 150 ? item : 0) < lim; }
  constraint c { a.sum() == t; }
  function int check();
    int s = 0, f = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (i < 150) f += a[i]; if (a[i] < 0 || a[i] > 100) bad++; end
    return bad + (s != t) + (p.constraint_mode() && f != h) + (q.constraint_mode() && !(f < lim));
  endfunction
endclass
class G;
  rand int a[300];
  constraint r { foreach (a[i]) a[i] inside {[10:20]}; }
  constraint c { a.sum() with (item.index < 100 ? item : 0) == 1500; a.sum() with (item.index < 200 ? item : 0) == 2400; a.sum() == 4500; }
endclass
module top;
  initial begin
    F x; G g; int bad, keep[300];
    x = new; x.q.constraint_mode(0); bad = 0;
    x.h = 6000; x.t = 14000; if (!x.randomize() || x.check()) bad++;
    foreach (keep[i]) keep[i] = x.a[i];
    x.h = 8000; x.t = 7000; if (x.randomize()) bad++;                 // 앞쪽이 전체보다 크다
    x.h = 1000; x.t = 16001; if (x.randomize()) bad++;                // 뒤쪽 150개로 15001은 안 된다
    x.h = 15001; x.t = 20000; if (x.randomize()) bad++;               // 앞쪽 150개로 15001은 안 된다
    x.h = -1; x.t = 5000; if (x.randomize()) bad++;
    foreach (keep[i]) if (keep[i] != x.a[i]) bad++;                   // 실패한 호출은 값을 바꾸지 않는다
    x.h = 1000; x.t = 16000; if (!x.randomize() || x.check()) bad++;  // 한 걸음 안쪽은 풀린다
    x.h = 15000; x.t = 15000; if (!x.randomize() || x.check()) bad++;
    $display("fixed sums %s", bad ? "FAIL" : "PASS");

    bad = 0; x.p.constraint_mode(0); x.q.constraint_mode(1);
    x.t = 20000; x.lim = 5000; if (x.randomize()) bad++;              // 앞쪽이 5000 미만이면 전체는 19999까지다
    x.lim = 5001; if (!x.randomize() || x.check()) bad++;
    x.t = 100; x.lim = 0; if (x.randomize()) bad++;
    x.lim = 1; if (!x.randomize() || x.check()) bad++;
    $display("open first sum %s", bad ? "FAIL" : "PASS");

    bad = 0; x.p.constraint_mode(1); x.q.constraint_mode(0); x.h = 6000; x.t = 14000;
    if (x.randomize() with { a.sum() with (item.index < 150 ? 0 : item) == 7999; }) bad++;
    if (!x.randomize() with { a.sum() with (item.index < 150 ? 0 : item) == 8000; } || x.check()) bad++;
    if (x.randomize() with { foreach (a[i]) i < 150 -> a[i] < 40; }) bad++;        // 앞쪽 150개가 39 이하면 5850까지다
    if (!x.randomize() with { foreach (a[i]) i < 150 -> a[i] <= 40; } || x.check()) bad++;
    $display("randomize with %s", bad ? "FAIL" : "PASS");

    g = new; bad = 0;
    if (g.randomize()) bad++;                                          // 가운데 100개의 합이 900이어야 하는데 가장 작은 합이 1000이다
    g.c.constraint_mode(0);
    if (!g.randomize() with { a.sum() with (item.index < 100 ? item : 0) == 1500; a.sum() with (item.index < 200 ? item : 0) == 2500; a.sum() == 4500; }) bad++;
    begin int s; s = 0; foreach (g.a[i]) if (i >= 100 && i < 200) s += g.a[i]; if (s != 1000) bad++; end
    $display("three sums %s", bad ? "FAIL" : "PASS");
  end
endmodule
