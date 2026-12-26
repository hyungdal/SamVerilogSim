// 호출 사이의 상태. 범위의 한계가 상태 변수라 호출마다 좁히는 폭이 달라지는 같은 제약(0을 걸침, 아주 좁음, 양수뿐, 음수뿐, 폭을 넘음), 범위 제약을 끄고 켜기, rand_mode로 굳힌 원소,
// 바뀌는 배열 크기, 번갈아 푸는 두 객체, 같은 시드의 재현성, 상수와의 견주기의 상수가 호출마다 바뀌는 경우.
class R;
  rand int a[]; int lo, hi, t; rand bit signed [11:0] x; int xl, xh;
  constraint r { foreach (a[i]) a[i] inside {[lo:hi]}; }
  constraint c { a.sum() == t; }
  constraint cx { x > xl; x <= xh; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (r.constraint_mode() && (a[i] < lo || a[i] > hi)) bad++; end return bad + (s != t) + (x <= xl) + (x > xh); endfunction
endclass
module top;
  R p, q;
  initial begin
    int bad, los[6], his[6], keep[];
    p = new; p.a = new[200]; p.xl = -5; p.xh = 5; bad = 0;
    los = '{-1000, -3, 0, -70000, -2, 100000}; his = '{1000, 3, 70000, -3, 1, 100003};
    for (int n = 0; n < 12; n++) begin
      int i; i = n % 6; p.lo = los[i]; p.hi = his[i]; p.t = 200 * ((los[i] + his[i]) / 2) + (n * 37) % 150;
      p.xl = -2048 + n * 300; p.xh = p.xl + 1 + n;
      if (!p.randomize() || p.check()) bad++;
    end
    $display("range moves between calls %s", bad ? "FAIL" : "PASS");

    bad = 0; p.xl = -2049; p.xh = 2047; p.a = new[40];
    p.lo = 100000000; p.hi = 107374182; p.t = int'(32'd4100000000); if (!p.randomize() || p.check()) bad++;     // 합이 int를 넘어 돈다
    p.lo = -4; p.hi = 4; p.t = 99; if (!p.randomize() || p.check()) bad++;
    p.r.constraint_mode(0); p.t = 123456789; if (!p.randomize() || p.check()) bad++;                          // 범위가 없다: 좁힐 수 없다
    p.r.constraint_mode(1); p.t = -139; if (!p.randomize() || p.check()) bad++;
    $display("wrapping, off and on %s", bad ? "FAIL" : "PASS");

    bad = 0; p.lo = -6; p.hi = 6; p.a = new[200];
    for (int i = 0; i < 200; i += 3) p.a[i] = (i % 13) - 6;
    for (int i = 0; i < 200; i += 3) p.a[i].rand_mode(0);
    for (int n = 0; n < 4; n++) begin
      p.t = (n - 2) * 300; if (!p.randomize() || p.check()) bad++;
      for (int i = 0; i < 200; i += 3) if (p.a[i] != (i % 13) - 6) bad++;
    end
    for (int i = 0; i < 200; i += 3) p.a[i].rand_mode(1);
    $display("held elements %s", bad ? "FAIL" : "PASS");

    bad = 0; p.lo = -40; p.hi = 40;
    foreach (los[i]) begin
      int n; n = i == 0 ? 31 : i == 1 ? 32 : i == 2 ? 33 : i == 3 ? 300 : i == 4 ? 4 : 64;
      p.a = new[n]; p.t = (i - 3) * 9 * (n / 4);
      if (!p.randomize() || p.check() || p.a.size() != n) bad++;
    end
    $display("array size changes %s", bad ? "FAIL" : "PASS");

    bad = 0; q = new; q.a = new[100]; q.lo = 5; q.hi = 900; q.xl = 0; q.xh = 1; p.a = new[100]; p.lo = -900; p.hi = -5; p.xl = -2; p.xh = -1;
    for (int n = 0; n < 4; n++) begin
      p.t = -30000 - n * 7000; q.t = 30000 + n * 7000;
      if (!p.randomize() || p.check() || p.x != -1) bad++;
      if (!q.randomize() || q.check() || q.x != 1) bad++;
    end
    $display("two objects in turn %s", bad ? "FAIL" : "PASS");

    bad = 0; p.lo = -500; p.hi = 500; p.t = 4321; p.xl = -100; p.xh = 100;
    p.srandom(77); void'(p.randomize()); keep = p.a; begin int x0; x0 = p.x;
      p.srandom(78); void'(p.randomize()); begin int d = 0; foreach (keep[i]) if (keep[i] != p.a[i]) d++; if (d < 30) bad++; end
      p.srandom(77); void'(p.randomize()); foreach (keep[i]) if (keep[i] != p.a[i]) bad++; if (p.x != x0) bad++; end
    $display("same seed, same answer %s", bad || p.check() ? "FAIL" : "PASS");
  end
endmodule
