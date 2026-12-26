// 해를 버리지 않는지. 상수와의 견주기로 만든 범위에서 모든 값이 고르게 나오는지(4비트 부호 있는 변수, 양 끝의 값 포함), 좁힌 합에서 원소 둘만 남기고 굳혔을 때 가능한 조합이 모두 나오는지,
// 0을 걸친 범위의 큰 합에서 원소가 범위의 양 끝까지 퍼지는지와 평균을 본다. 폭을 한 비트 좁게 잡거나 부호 비트를 잘못 잇는 변이를 잡는다.
class K;
  rand bit signed [3:0] s; rand bit [4:0] u; rand int w;
  constraint c { s >= -3; s <= 4; u > 5; u < 30; w > -3; w <= 2; }
endclass
class P #(int LO = -2, int HI = 2);
  rand int a[48]; int t;
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  constraint c { a.sum() == t; }
endclass
class Z;
  rand int a[256]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-8:7]}; }
  constraint c { a.sum() == t; }
endclass
module top;
  K k; P #(-2, 2) p; P #(-9, -5) n; P #(-1, 0) b; Z z;
  initial begin
    int cs[int], cu[int], cw[int], bad, lo, hi;
    k = new; bad = 0;
    for (int i = 0; i < 800; i++) begin if (!k.randomize()) bad++; cs[k.s]++; cu[k.u]++; cw[k.w]++; end
    if (cs.num() != 8 || cu.num() != 24 || cw.num() != 5) bad++;
    lo = 800; hi = 0; foreach (cs[v]) begin if (v < -3 || v > 4) bad++; if (cs[v] < lo) lo = cs[v]; if (cs[v] > hi) hi = cs[v]; end
    $display("every value of the signed range %s", bad == 0 && lo > 60 && hi < 150 ? "PASS" : "FAIL");
    lo = 800; hi = 0; foreach (cu[v]) begin if (v <= 5 || v >= 30) bad++; if (cu[v] < lo) lo = cu[v]; if (cu[v] > hi) hi = cu[v]; end
    $display("every value of the unsigned range %s", bad == 0 && lo > 12 && hi < 60 ? "PASS" : "FAIL");
    lo = 800; hi = 0; foreach (cw[v]) begin if (v <= -3 || v > 2) bad++; if (cw[v] < lo) lo = cw[v]; if (cw[v] > hi) hi = cw[v]; end
    $display("every value of the int range %s", bad == 0 && lo > 110 && hi < 215 ? "PASS" : "FAIL");

    // 이웃한 두 원소만 열어 둔다: 합이 s면 (x, s - x)의 모든 조합이 나와야 한다
    p = new; bad = 0;
    foreach (p.a[i]) begin p.a[i] = (i % 5) - 2; if (i != 32 && i != 33) p.a[i].rand_mode(0); end
    for (int s = -4; s <= 4; s++) begin
      bit seen[int]; int want; seen.delete();
      p.t = s; foreach (p.a[i]) if (i != 32 && i != 33) p.t += p.a[i];
      for (int i = 0; i < 60; i++) begin if (!p.randomize() || p.a[32] + p.a[33] != s || p.a[32] < -2 || p.a[32] > 2 || p.a[33] < -2 || p.a[33] > 2) bad++; seen[p.a[32]] = 1; end
      want = 5 - (s < 0 ? -s : s); if (seen.num() != want) bad++;
    end
    $display("all pairs across zero %s", bad ? "FAIL" : "PASS");
    n = new; bad = 0;
    foreach (n.a[i]) begin n.a[i] = -5 - (i % 5); if (i != 8 && i != 9) n.a[i].rand_mode(0); end
    for (int s = -18; s <= -10; s++) begin
      bit seen[int]; int want; seen.delete();
      n.t = s; foreach (n.a[i]) if (i != 8 && i != 9) n.t += n.a[i];
      for (int i = 0; i < 60; i++) begin if (!n.randomize() || n.a[8] + n.a[9] != s || n.a[8] < -9 || n.a[8] > -5) bad++; seen[n.a[8]] = 1; end
      want = 5 - (s < -14 ? -14 - s : s + 14); if (seen.num() != want) bad++;
    end
    $display("all pairs below zero %s", bad ? "FAIL" : "PASS");
    b = new; bad = 0;   // 한 비트짜리 범위 -1~0: 열린 셋 가운데 -1의 수가 맞아야 한다
    foreach (b.a[i]) begin b.a[i] = -(i % 2); if (i > 2) b.a[i].rand_mode(0); end
    for (int s = -3; s <= 0; s++) begin
      bit seen[int]; seen.delete();
      b.t = s; for (int i = 3; i < 48; i++) b.t += b.a[i];
      for (int i = 0; i < 40; i++) begin if (!b.randomize() || b.a[0] + b.a[1] + b.a[2] != s) bad++; seen[b.a[0] * 4 + b.a[1] * 2 + b.a[2]] = 1; end
      if (seen.num() != (s == 0 || s == -3 ? 1 : 3)) bad++;
    end
    $display("one-bit range %s", bad ? "FAIL" : "PASS");

    z = new; bad = 0;
    begin int cnt[int], tot; tot = 0;
      for (int i = 0; i < 12; i++) begin
        z.t = -128; if (!z.randomize()) bad++;      // 평균 -0.5: 범위의 한가운데
        foreach (z.a[j]) begin cnt[z.a[j]]++; tot += z.a[j]; if (z.a[j] < -8 || z.a[j] > 7) bad++; end
      end
      lo = 100000; hi = 0; foreach (cnt[v]) begin if (cnt[v] < lo) lo = cnt[v]; if (cnt[v] > hi) hi = cnt[v]; end
      $display("spread to both ends %s", bad == 0 && cnt.num() == 16 && tot == -128 * 12 && lo > 90 && hi < 420 ? "PASS" : "FAIL");
      if (!(bad == 0 && cnt.num() == 16 && lo > 90 && hi < 420)) $display("  num=%0d lo=%0d hi=%0d", cnt.num(), lo, hi);
    end
  end
endmodule
