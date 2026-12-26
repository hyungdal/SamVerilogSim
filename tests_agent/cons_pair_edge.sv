// 한 배열에 걸린 두 합의 경계: 나누는 자리 k가 0, 1, 31, 32, 33, 가운데, 끝 바로 앞, 끝(두 합이 같은 합이 된다),
// 앞쪽 합이 가장 작은 값·가장 큰 값과 그 안쪽 한 걸음, 뒤쪽이 가장 작은 값·가장 큰 값이 되는 합, 0을 걸친 범위,
// 항이 31, 32, 33개인 배열(마디 먼저 굳히기를 쓰는 경계), 64비트 원소와 4비트 원소.
class K;
  rand int a[]; int k, h, t, lo, hi;
  constraint r { foreach (a[i]) a[i] inside {[lo:hi]}; }
  constraint c { a.sum() with (item.index < k ? item : 0) == h; a.sum() == t; }
  function int check();
    int s = 0, p = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (i < k) p += a[i]; if (a[i] < lo || a[i] > hi) bad++; end
    return bad + (s != t) + (p != h);
  endfunction
  function int go(int kk, int hh, int tt); k = kk; h = hh; t = tt; return randomize() && !check(); endfunction
endclass
class L;
  rand longint a[128];
  constraint r { foreach (a[i]) a[i] inside {[64'sd4000000000:64'sd4000000100]}; }
  constraint c { a.sum() with (item.index < 64 ? item : 0) == 64 * 64'sd4000000000 + 3000; a.sum() == 128 * 64'sd4000000000 + 7000; }
  function int check();
    longint s = 0, p = 0; int bad = 0;
    foreach (a[i]) begin s += a[i]; if (i < 64) p += a[i]; if (a[i] < 64'sd4000000000 || a[i] > 64'sd4000000100) bad++; end
    return bad + (s != 128 * 64'sd4000000000 + 7000) + (p != 64 * 64'sd4000000000 + 3000);
  endfunction
endclass
class Q;
  rand bit [3:0] a[200];
  constraint c { a.sum() with (item.index < 77 ? int'(item) : 0) == 500; a.sum() with (int'(item)) == 1700; }
  function int check();
    int s = 0, p = 0;
    foreach (a[i]) begin s += a[i]; if (i < 77) p += a[i]; end
    return (s != 1700) + (p != 500);
  endfunction
endclass
module top;
  initial begin
    K x; L l; Q q; int bad;
    x = new; x.a = new[300]; x.lo = 0; x.hi = 100; bad = 0;
    if (!x.go(0, 0, 14000)) bad++;          // 앞쪽이 비었다
    if (!x.go(1, 37, 14000)) bad++;
    if (!x.go(31, 1500, 14000)) bad++;
    if (!x.go(32, 1500, 14000)) bad++;
    if (!x.go(33, 1500, 14000)) bad++;
    if (!x.go(150, 7000, 14000)) bad++;
    if (!x.go(299, 13950, 14000)) bad++;
    if (!x.go(300, 14000, 14000)) bad++;    // 두 합이 같은 합이다
    if (!x.go(400, 14000, 14000)) bad++;
    $display("split places %s", bad ? "FAIL" : "PASS");

    bad = 0;
    if (!x.go(150, 0, 7000)) bad++;         // 앞쪽이 모두 0
    foreach (x.a[i]) if (i < 150 && x.a[i] != 0) bad++;
    if (!x.go(150, 1, 7000)) bad++;
    if (!x.go(150, 15000, 22000)) bad++;    // 앞쪽이 모두 100
    foreach (x.a[i]) if (i < 150 && x.a[i] != 100) bad++;
    if (!x.go(150, 14999, 22000)) bad++;
    if (!x.go(150, 7000, 7000)) bad++;      // 뒤쪽이 모두 0
    foreach (x.a[i]) if (i >= 150 && x.a[i] != 0) bad++;
    if (!x.go(150, 7000, 22000)) bad++;     // 뒤쪽이 모두 100
    foreach (x.a[i]) if (i >= 150 && x.a[i] != 100) bad++;
    if (!x.go(150, 7000, 21999)) bad++;
    if (!x.go(150, 0, 0)) bad++;
    if (!x.go(150, 15000, 30000)) bad++;
    $display("smallest and largest sums %s", bad ? "FAIL" : "PASS");

    bad = 0; x.lo = -50; x.hi = 50;
    if (!x.go(150, -3000, 1000)) bad++;
    if (!x.go(150, 0, 0)) bad++;
    if (!x.go(100, 4990, -5010)) bad++;
    if (!x.go(150, -7500, -15000)) bad++;
    $display("range across zero %s", bad ? "FAIL" : "PASS");

    bad = 0; x.lo = 0; x.hi = 100;
    for (int n = 31; n <= 33; n++) begin
      x.a = new[n];
      if (!x.go(16, 700, 1500)) bad++;
      if (!x.go(n - 1, 1450, 1500)) bad++;
      if (!x.go(15, 0, (n - 15) * 100)) bad++;
    end
    $display("31 to 33 terms %s", bad ? "FAIL" : "PASS");

    l = new; bad = 0; repeat (2) if (!l.randomize() || l.check()) bad++;
    q = new; repeat (2) if (!q.randomize() || q.check()) bad++;
    $display("wide and narrow elements %s", bad ? "FAIL" : "PASS");
  end
endmodule
