// 경계. 상수와의 견주기(상수 쪽 비트를 따라 만든 회로)를 4비트 변수의 모든 상수에서 값을 다 세어 견주고, int·64비트·70비트의 양 끝 상수를 본다.
// 좁힌 합은 범위가 2의 거듭제곱에 꼭 맞을 때와 한 칸 넘을 때, 값이 하나뿐인 음수 범위, 합이 int를 넘어 도는 범위(좁히지 않는다)를 본다.
class C4;   // 부호 있는 4비트와 부호 없는 4비트를 상수 k와 견준다. op: 0 <, 1 <=, 2 >, 3 >=, 4 k < x, 5 k >= x
  rand bit signed [3:0] s; rand bit [3:0] u; int k, op;
  constraint cs { op == 0 -> s < k; op == 1 -> s <= k; op == 2 -> s > k; op == 3 -> s >= k; op == 4 -> k < s; op == 5 -> k >= s; }
  constraint cu { op == 0 -> u < k; op == 1 -> u <= k; op == 2 -> u > k; op == 3 -> u >= k; op == 4 -> k < u; op == 5 -> k >= u; }
  function bit holds(int x); case (op) 0: return x < k; 1: return x <= k; 2: return x > k; 3: return x >= k; 4: return k < x; default: return k >= x; endcase endfunction
  function bit holdu(int unsigned x); int unsigned v = k; case (op) 0: return x < v; 1: return x <= v; 2: return x > v; 3: return x >= v; 4: return v < x; default: return v >= x; endcase endfunction   // 부호 없는 변수와의 견주기는 부호 없이 한다(11.8.1)
endclass
class W;
  rand int i; rand longint l; rand bit [69:0] w; rand bit signed [69:0] ws; int m;
  constraint c0 { m == 0 -> i >= -2147483647 - 1 && i <= -2147483647; }
  constraint c1 { m == 1 -> i >= 2147483646; }
  constraint c2 { m == 2 -> l <= -64'sh7fff_ffff_ffff_ffff; }
  constraint c3 { m == 3 -> l > 64'sh7fff_ffff_ffff_fffd; }
  constraint c4 { m == 4 -> w >= 70'h3f_ffff_ffff_ffff_fffe; }
  constraint c5 { m == 5 -> w < 70'd2; }
  constraint c6 { m == 6 -> ws < -70'sh1f_ffff_ffff_ffff_fffe; }
  constraint c7 { m == 7 -> ws >= 70'sh1f_ffff_ffff_ffff_ffff; }
  constraint c8 { m == 8 -> i > -3 && i < 2; }
endclass
class S #(int N = 64, int LO = -1024, int HI = 1023);
  rand int a[N]; int t;
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < LO || a[i] > HI) bad++; end return bad + (s != t); endfunction
endclass
module top;
  C4 c; W w; S #(64, -1024, 1023) p; S #(64, -1025, 1023) q; S #(64, -1024, 1024) r; S #(40, -5, -5) one; S #(40, 50000000, 60000000) big; S #(33, -1, 0) tiny;
  initial begin
    int bad = 0, seen[int];
    c = new;
    for (int op = 0; op < 6; op++) for (int k = -9; k <= 16; k++) begin
      int ns, nu, gs, gu; bit ss[int], su[int];
      ns = 0; nu = 0; gs = 0; gu = 0; ss.delete(); su.delete(); c.op = op; c.k = k;
      for (int x = -8; x < 8; x++) if (c.holds(x)) ns++;
      for (int x = 0; x < 16; x++) if (c.holdu(x)) nu++;
      c.cu.constraint_mode(0); c.cs.constraint_mode(1);
      for (int n = 0; n < (ns ? 40 : 1); n++) if (c.randomize()) begin gs++; if (!c.holds(c.s)) bad++; ss[c.s] = 1; end
      c.cu.constraint_mode(1); c.cs.constraint_mode(0);
      for (int n = 0; n < (nu ? 40 : 1); n++) if (c.randomize()) begin gu++; if (!c.holdu(c.u)) bad++; su[c.u] = 1; end
      if ((ns == 0) != (gs == 0) || (nu == 0) != (gu == 0)) bad++;               // 풀 수 있는 것만 풀린다
      if (ns && ns <= 3 && ss.num() != ns) bad++;                                // 값이 몇 안 되면 40번 안에 모두 나온다
      if (nu && nu <= 3 && su.num() != nu) bad++;
      if (ns > 3 && ss.num() < 4) bad++; if (nu > 3 && su.num() < 4) bad++;
    end
    $display("4-bit against every constant %s", bad ? "FAIL" : "PASS");

    w = new; bad = 0;
    for (int n = 0; n < 12; n++) begin
      w.m = 0; if (!w.randomize() || w.i > -2147483647) bad++; seen[w.i] = 1;
    end
    $display("int low end %s", bad == 0 && seen.num() == 2 ? "PASS" : "FAIL"); bad = 0;
    for (int n = 0; n < 8; n++) begin
      w.m = 1; if (!w.randomize() || w.i < 2147483646) bad++;
      w.m = 2; if (!w.randomize() || w.l > -64'sh7fff_ffff_ffff_ffff) bad++;
      w.m = 3; if (!w.randomize() || w.l < 64'sh7fff_ffff_ffff_fffe) bad++;
      w.m = 4; if (!w.randomize() || w.w < 70'h3f_ffff_ffff_ffff_fffe) bad++;
      w.m = 5; if (!w.randomize() || w.w > 1) bad++;
      w.m = 6; if (!w.randomize() || w.ws >= -70'sh1f_ffff_ffff_ffff_fffe) bad++;
      w.m = 7; if (!w.randomize() || w.ws != 70'sh1f_ffff_ffff_ffff_ffff) bad++;
      w.m = 8; if (!w.randomize() || w.i < -2 || w.i > 1) bad++;
    end
    $display("ends of int, 64 and 70 bits %s", bad ? "FAIL" : "PASS");

    p = new; q = new; r = new; bad = 0;
    p.t = -1024 * 64; if (!p.randomize() || p.check()) bad++;  p.t = 1023 * 64; if (!p.randomize() || p.check()) bad++;
    p.t = -1024 * 64 + 1; if (!p.randomize() || p.check()) bad++;  p.t = 1023 * 64 - 1; if (!p.randomize() || p.check()) bad++;
    p.t = -1024 * 64 - 1; if (p.randomize()) bad++;  p.t = 1023 * 64 + 1; if (p.randomize()) bad++;
    $display("range fits a power of two %s", bad ? "FAIL" : "PASS"); bad = 0;
    q.t = -1025 * 64; if (!q.randomize() || q.check()) bad++;  q.t = -1025 * 64 - 1; if (q.randomize()) bad++;  q.t = -31; if (!q.randomize() || q.check()) bad++;
    r.t = 1024 * 64; if (!r.randomize() || r.check()) bad++;  r.t = 1024 * 64 + 1; if (r.randomize()) bad++;  r.t = 77; if (!r.randomize() || r.check()) bad++;
    $display("one past a power of two %s", bad ? "FAIL" : "PASS"); bad = 0;
    one = new; one.t = -200; if (!one.randomize() || one.check()) bad++; one.t = -199; if (one.randomize()) bad++;
    tiny = new; tiny.t = -33; if (!tiny.randomize() || tiny.check()) bad++; tiny.t = 0; if (!tiny.randomize() || tiny.check()) bad++; tiny.t = -17; if (!tiny.randomize() || tiny.check()) bad++; tiny.t = 1; if (tiny.randomize()) bad++;
    $display("single value and one-bit range %s", bad ? "FAIL" : "PASS"); bad = 0;
    big = new;   // 합이 int를 넘는다: 잘려서 도는 값이 목표다
    big.t = int'(32'd2200000000); if (!big.randomize() || big.check()) bad++;
    big.t = 2100000000; if (!big.randomize() || big.check()) bad++;
    big.t = 1999999999; if (big.randomize()) bad++;
    $display("sum wraps past int %s", bad ? "FAIL" : "PASS");
  end
endmodule
