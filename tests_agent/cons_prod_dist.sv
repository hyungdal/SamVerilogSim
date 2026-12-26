// product()의 마디를 셈으로 굳히기의 분포(세션 47). 마디의 값을 두 자식으로 가를 때 가짓수의 곱에 비례하게 뽑으므로, 곱 제약만 있으면 해마다 확률이 같아야 한다(18.5).
// 해를 손으로 셀 수 있는 작은 곱으로 빈도를 본다(허용 폭은 넓게 둔다: 기대 빈도의 절반~두 배 안쪽).
class P2;   // 1~6 둘의 곱이 12: (2,6) (3,4) (4,3) (6,2)가 1/4씩
  rand int a[2];
  constraint c { foreach (a[i]) a[i] inside {[1:6]}; a.product() == 12; }
endclass
class P4;   // 1~4 넷의 곱이 16: 해는 19개고 a[0]이 1, 2, 4인 해가 6, 7, 6개다
  rand int a[4];
  constraint c { foreach (a[i]) a[i] inside {[1:4]}; a.product() == 16; }
endclass
class PO;   // 1~6 둘의 곱이 10~20: 해는 13개고 곱이 12인 해가 4개, 16인 해가 1개다
  rand int a[2];
  constraint c { foreach (a[i]) a[i] inside {[1:6]}; a.product() inside {[10:20]}; }
endclass
class PZ;   // 0~2 셋의 곱이 0: 해는 27 - 8 = 19개고 어느 원소든 0인 해가 9개, 1과 2는 5개씩이다
  rand int a[3];
  constraint c { foreach (a[i]) a[i] inside {[0:2]}; a.product() == 0; }
endclass
class PL;   // 1~4인 원소 24개의 곱이 2^24: 3은 못 나오고, 원소마다 1과 4가 같은 빈도로 나온다(1과 4를 맞바꾼 해가 짝이다)
  rand int a[24];
  constraint c { foreach (a[i]) a[i] inside {[1:4]}; a.product() == 1 << 24; }
endclass
module top;
  P2 p2 = new; P4 p4 = new; PO po = new; PZ pz = new; PL pl = new; int n[8], bad, n1, n4, n2;
  function automatic bit near(int got, real want); return got > want * 0.5 && got < want * 2.0; endfunction
  initial begin
    bad = 0; foreach (n[i]) n[i] = 0;
    repeat (400) begin if (!p2.randomize() || p2.a[0] * p2.a[1] != 12) bad++; n[p2.a[0]]++; end
    if (!near(n[2], 100) || !near(n[3], 100) || !near(n[4], 100) || !near(n[6], 100)) bad++;
    $display("two elements, four solutions %s", bad ? "FAIL" : "PASS");
    bad = 0; foreach (n[i]) n[i] = 0;
    repeat (380) begin if (!p4.randomize() || p4.a[0] * p4.a[1] * p4.a[2] * p4.a[3] != 16) bad++; n[p4.a[0]]++; end
    if (!near(n[1], 120) || !near(n[2], 140) || !near(n[4], 120) || n[3]) bad++;
    $display("four elements, nineteen solutions %s", bad ? "FAIL" : "PASS");
    bad = 0; n1 = 0; n2 = 0;
    repeat (520) begin if (!po.randomize()) bad++; if (po.a[0] * po.a[1] == 12) n1++; if (po.a[0] * po.a[1] == 16) n2++; if (po.a[0] * po.a[1] < 10 || po.a[0] * po.a[1] > 20) bad++; end
    if (!near(n1, 160) || !near(n2, 40)) bad++;
    $display("open product %s", bad ? "FAIL" : "PASS");
    bad = 0; foreach (n[i]) n[i] = 0;
    repeat (380) begin if (!pz.randomize() || pz.a[0] * pz.a[1] * pz.a[2] != 0) bad++; n[pz.a[0]]++; n[4 + pz.a[2]]++; end
    if (!near(n[0], 180) || !near(n[1], 100) || !near(n[2], 100) || !near(n[4], 180) || !near(n[5], 100) || !near(n[6], 100)) bad++;
    $display("zero product %s", bad ? "FAIL" : "PASS");
    bad = 0; n1 = 0; n4 = 0; n2 = 0;
    repeat (60) begin if (!pl.randomize()) bad++; foreach (pl.a[i]) begin n1 += pl.a[i] == 1; n4 += pl.a[i] == 4; n2 += pl.a[i] == 2; if (pl.a[i] == 3) bad++; end end
    if (n1 != n4 || !near(n2, 60 * 24 * 0.4) || !near(n1, 60 * 24 * 0.3)) bad++;   // 4의 수와 1의 수는 늘 같다(2^24를 24개가 나눈다)
    $display("many elements %s", bad ? "FAIL" : "PASS");
  end
endmodule
