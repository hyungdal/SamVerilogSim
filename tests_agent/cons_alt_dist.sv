// 두 갈래가 모두 원소의 식인 큰 합의 분포(세션 50): 갈래를 한 트리로 모아도 원소는 그냥 합처럼 평균 둘레에 퍼져야 하고, 앞쪽 원소나 한 갈래가 합을 다 가져가면 안 된다.
// (1) int 100개(0~20)의 `sum() with (item.index % 2 ? item : -item) == 0`: 자리마다의 평균이 7~13, 값 0~20이 모두 나온다.
// (2) 같은 계수의 두 갈래(`item.index < 50 ? item + 1 : item - 1`)는 한 트리라 그냥 합과 같다. (3) 세 갈래(1, -1, 2배). (4) 식에 걸리지 않은 원소는 제 범위에서 고르다.
// (5) 한 갈래에 열린 원소가 둘뿐이면 조합이 고르게 나온다.
class D #(int M = 0);
  rand int b[100];
  constraint c {
    foreach (b[i]) b[i] inside {[0:20]};
    if (M == 0) b.sum() with (item.index % 2 ? item : -item) == 0;
    if (M == 1) b.sum() with (item.index < 50 ? item + 1 : item - 1) == 1000;
    if (M == 2) b.sum() with (item.index % 3 == 0 ? item : item.index % 3 == 1 ? -item : 2 * item) == 34 * 10 - 33 * 10 + 33 * 20;
    if (M == 3) b.sum() with (item.index < 25 ? item : item.index < 50 ? -item : 0) == 0;
  }
endclass
class P;   // 46개가 state로 굳고 같은 갈래의 둘만 열려 있다
  rand int b[48];
  constraint c { foreach (b[i]) b[i] inside {[5:9]}; b.sum() with (item.index % 2 ? item : -item) == 14 - 7 * 2; }
endclass
module top;
  D #(0) d0 = new; D #(1) d1 = new; D #(2) d2 = new; D #(3) d3 = new; P p = new;
  int bad, sum[100], hit[21], cnt[int];
  task automatic run(input int m, input int first, input int last);
    int ok; sum = '{default: 0}; hit = '{default: 0};
    repeat (100) begin
      case (m) 0: ok = d0.randomize(); 1: ok = d1.randomize(); 2: ok = d2.randomize(); default: ok = d3.randomize(); endcase
      if (!ok) bad++;
      for (int i = 0; i < 100; i++) begin int v = m == 0 ? d0.b[i] : m == 1 ? d1.b[i] : m == 2 ? d2.b[i] : d3.b[i]; sum[i] += v; if (i >= first && i <= last) hit[v]++; end
    end
    for (int i = first; i <= last; i++) if (sum[i] < 100 * 7 || sum[i] > 100 * 13) bad++;   // 자리마다의 평균은 10 둘레다(표준편차 6/√100 = 0.6이라 7~13은 5배다)
    for (int v = 0; v <= 20; v++) if (!hit[v]) bad++;
  endtask
  initial begin
    bad = 0; run(0, 0, 99);
    $display("odd minus even: every position near the mean %s", bad ? "FAIL" : "PASS");
    bad = 0; run(1, 0, 99);
    $display("two branches in one tree: every position near the mean %s", bad ? "FAIL" : "PASS");
    bad = 0; run(2, 0, 99);
    $display("three branches: every position near the mean %s", bad ? "FAIL" : "PASS");
    bad = 0; run(3, 0, 49);
    for (int i = 50; i < 100; i++) if (sum[i] < 100 * 7 || sum[i] > 100 * 13) bad++;   // 합에 들지 않은 원소: 0~20에서 고르다
    $display("half under the sum, half free %s", bad ? "FAIL" : "PASS");
    bad = 0; foreach (p.b[i]) p.b[i] = 7; for (int i = 0; i < 48; i++) if (i != 3 && i != 41) p.b[i].rand_mode(0);
    repeat (200) begin if (!p.randomize() || p.b[3] + p.b[41] != 14) bad++; cnt[p.b[3]]++; end
    if (cnt.size() != 5) bad++;                                  // (5,9) (6,8) (7,7) (8,6) (9,5)
    foreach (cnt[v]) if (cnt[v] < 20 || cnt[v] > 65) bad++;      // 조합마다 40번쯤
    $display("two open elements in one branch: every pair %s", bad ? "FAIL" : "PASS");
  end
endmodule
