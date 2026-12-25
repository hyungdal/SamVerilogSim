// 좁힌 회로의 경계: 견주는 폭이 값의 구간에 꼭 맞는 범위(-2^k ~ 2^k-1, 한 칸 넘는 범위), 폭을 좁힐 수 없는 범위(int의 양 끝 근처),
// 64비트 원소, 값이 하나뿐인 범위, 가장 작은 합과 큰 합(해가 하나)과 그 안쪽·바깥쪽 1.
class R #(int N = 64, int LO = 0, int HI = 0);
  rand int a[N]; int t;
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  constraint c { a.sum() == t; }
  function int check();
    int s = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (a[i] < LO || a[i] > HI) bad++; end
    return bad + (s != t);
  endfunction
endclass
class L #(int N = 40, longint LO = 0, longint HI = 0);   // 64비트
  rand longint a[N]; longint t;
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  constraint c { a.sum() == t; }
  function int check();
    longint s = 0; int bad = 0;
    foreach (a[i]) begin s += a[i]; if (a[i] < LO || a[i] > HI) bad++; end
    return bad + (s != t);
  endfunction
endclass
module top;
  // 원소 64개: 합의 구간이 2의 거듭제곱에 꼭 맞는다(-64*16 = -1024, 64*15 = 960), 한 칸 넘는다(-17, 16)
  R #(64, -16, 15) e1; R #(64, -17, 15) e2; R #(64, -16, 16) e3; R #(64, 1, 16) e4; R #(64, -16, -1) e5;
  R #(33, 63999990, 64000000) hi; R #(33, -64000000, -63999990) lo;   // 합이 int의 끝 근처(33 * 64000000 = 2112000000)
  R #(100, 7, 7) one; R #(100, -7, -7) onen;
  L #(40, 64'sd5_000_000_000, 64'sd5_000_001_000) lp; L #(40, -64'sd5_000_001_000, -64'sd5_000_000_000) ln; L #(40, -64'sd3_000_000_000, 64'sd3_000_000_000) lz;
  `define ENDS(o, mn, mx) \
    bad = 0; \
    o.t = mn; if (!o.randomize() || o.check()) bad++; \
    o.t = mx; if (!o.randomize() || o.check()) bad++; \
    o.t = mn + 1; if (!o.randomize() || o.check()) bad++; \
    o.t = mx - 1; if (!o.randomize() || o.check()) bad++; \
    o.t = mn - 1; if (o.randomize()) bad++; \
    o.t = mx + 1; if (o.randomize()) bad++; \
    for (int i = 1; i < 8; i++) begin o.t = mn + (mx - mn) / 8 * i; if (!o.randomize() || o.check()) bad++; end
  initial begin
    int bad;
    e1 = new; `ENDS(e1, -1024, 960) $display("fits a power of two %s", bad ? "FAIL" : "PASS");
    e2 = new; `ENDS(e2, -1088, 960) $display("one below %s", bad ? "FAIL" : "PASS");
    e3 = new; `ENDS(e3, -1024, 1024) $display("one above %s", bad ? "FAIL" : "PASS");
    e4 = new; `ENDS(e4, 64, 1024) $display("from one %s", bad ? "FAIL" : "PASS");
    e5 = new; `ENDS(e5, -1024, -64) $display("up to minus one %s", bad ? "FAIL" : "PASS");
    hi = new; `ENDS(hi, 2111999670, 2112000000) $display("near int max %s", bad ? "FAIL" : "PASS");
    lo = new; `ENDS(lo, -2112000000, -2111999670) $display("near int min %s", bad ? "FAIL" : "PASS");
    one = new; bad = 0;
    one.t = 700; if (!one.randomize() || one.check()) bad++;
    one.t = 699; if (one.randomize()) bad++;
    one.t = 701; if (one.randomize()) bad++;
    onen = new;
    onen.t = -700; if (!onen.randomize() || onen.check()) bad++;
    onen.t = -699; if (onen.randomize()) bad++;
    $display("single value %s", bad ? "FAIL" : "PASS");
    lp = new; bad = 0;
    lp.t = 64'sd200_000_000_000; if (!lp.randomize() || lp.check()) bad++;
    lp.t = 64'sd200_000_040_000; if (!lp.randomize() || lp.check()) bad++;
    lp.t = 64'sd200_000_017_777; if (!lp.randomize() || lp.check()) bad++;
    lp.t = 64'sd200_000_040_001; if (lp.randomize()) bad++;
    lp.t = 64'sd199_999_999_999; if (lp.randomize()) bad++;
    $display("64-bit positive %s", bad ? "FAIL" : "PASS");
    ln = new; bad = 0;
    ln.t = -64'sd200_000_000_000; if (!ln.randomize() || ln.check()) bad++;
    ln.t = -64'sd200_000_040_000; if (!ln.randomize() || ln.check()) bad++;
    ln.t = -64'sd200_000_023_456; if (!ln.randomize() || ln.check()) bad++;
    ln.t = -64'sd200_000_040_001; if (ln.randomize()) bad++;
    $display("64-bit negative %s", bad ? "FAIL" : "PASS");
    lz = new; bad = 0;
    lz.t = 0; if (!lz.randomize() || lz.check()) bad++;
    lz.t = 64'sd120_000_000_000; if (!lz.randomize() || lz.check()) bad++;
    lz.t = -64'sd119_999_999_999; if (!lz.randomize() || lz.check()) bad++;
    lz.t = 64'sd77_000_000_001; if (!lz.randomize() || lz.check()) bad++;
    lz.t = 64'sd120_000_000_001; if (lz.randomize()) bad++;
    $display("64-bit across zero %s", bad ? "FAIL" : "PASS");
  end
endmodule
