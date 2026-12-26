// 뺄셈이 낀 긴 식의 분포(세션 48): 트리 둘의 차로 풀어도 원소가 한쪽으로 쏠리면 안 된다.
// (1) int 64개(0~20)의 번갈아 더하고 뺀 식 == 0: 자리마다의 평균이 7~13이고 값 0~20이 모두 나온다(더하는 쪽과 빼는 쪽 모두).
// (2) 2비트 원소 넷의 `a - b + c - d == 0`은 해가 44개다: 모두 나오고 어느 해도 지나치게 잦거나 드물지 않다.
// (3) 열린 원소가 둘뿐이면(`x - y == 3`) 일곱 조합이 모두 나오고 어느 것도 드물지 않다. (4) 식에 들지 않은 원소는 제 범위에서 고르다.
`define P(i) a[i] - a[i+1] + a[i+2] - a[i+3]
`define P16(i) `P(i) + `P(i+4) + `P(i+8) + `P(i+12)
class D;
  rand int a[80];
  constraint c { foreach (a[i]) a[i] inside {[0:20]}; `P16(0) + `P16(16) + `P16(32) + `P16(48) == 0; }
endclass
class Q; rand bit [1:0] a[4]; constraint c { a[0] - a[1] + a[2] - a[3] == 0; } endclass
class P;   // 여섯 가운데 넷이 state로 굳고 둘만 열려 있다
  rand int a[6];
  constraint c { foreach (a[i]) a[i] inside {[0:9]}; a[0] - a[1] + a[2] - a[3] + a[4] - a[5] == 3; }
endclass
module top;
  D d = new; Q q = new; P p = new;
  int bad, sum[80], hit[2][21], cnt[int];
  initial begin
    bad = 0;
    repeat (100) begin if (!d.randomize()) bad++; foreach (d.a[i]) begin sum[i] += d.a[i]; if (i < 64) hit[i % 2][d.a[i]]++; end end
    for (int i = 0; i < 64; i++) if (sum[i] < 100 * 7 || sum[i] > 100 * 13) bad++;   // 표준편차 6/√100 = 0.6이라 7~13은 5배다
    for (int v = 0; v <= 20; v++) if (!hit[0][v] || !hit[1][v]) bad++;
    $display("alternating expression: every position near the mean %s", bad ? "FAIL" : "PASS");
    bad = 0; for (int i = 64; i < 80; i++) if (sum[i] < 100 * 7 || sum[i] > 100 * 13) bad++;
    $display("elements outside the expression are uniform %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (4400) begin if (!q.randomize() || q.a[0] - q.a[1] + q.a[2] - q.a[3] != 0) bad++; cnt[{q.a[0], q.a[1], q.a[2], q.a[3]}]++; end
    if (cnt.size() != 44) bad++;
    foreach (cnt[v]) if (cnt[v] < 25 || cnt[v] > 330) bad++;   // 해마다 100번쯤(작은 합도 마디를 먼저 굳히는 검증용 빌드에서는 끝 값의 해가 200번쯤 나온다)
    $display("four small elements: all 44 solutions %s", bad ? "FAIL" : "PASS");
    bad = 0; cnt.delete(); foreach (p.a[i]) p.a[i] = 4; for (int i = 0; i < 6; i++) if (i != 2 && i != 5) p.a[i].rand_mode(0);
    repeat (210) begin if (!p.randomize() || p.a[2] - p.a[5] != 3) bad++; cnt[p.a[2]]++; end
    if (cnt.size() != 7) bad++;                                 // (3,0) (4,1) … (9,6)
    foreach (cnt[v]) if (cnt[v] < 5 || cnt[v] > 70) bad++;      // 조합마다 30번쯤(검증용 빌드처럼 두 트리의 뿌리부터 고르는 길에서는 가운데가 45번, 끝이 14번쯤이다)
    $display("two open elements: every pair %s", bad ? "FAIL" : "PASS");
  end
endmodule
