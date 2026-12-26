// 셈으로 뽑는 unique와 합의 분포. 5비트 20개의 합이 가장 작은 합 + 2면 가능한 집합이 둘, + 3이면 셋이다: 90번 풀어 집합마다 고르게 나오는지 본다
// (고르면 집합당 45번, 30번쯤이다. 시작한 집합에 머무는 변이는 한 집합만 나온다). 가장 큰 값이 어느 원소에 가는지도 치우치지 않아야 한다.
// 원소 하나의 범위가 좁으면(a[0] < 4) 그 원소는 제 범위의 값을 고르게 가져야 한다. 고치기 전 빌드는 30초 안에 끝나지 않는다.
class U;
  rand bit [4:0] a[20]; int k; bit narrow;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  constraint n { if (narrow) a[0] < 4; }
endclass
module top;
  initial begin
    U p; int cnt[int], bad, front, low[4], ks[$];
    p = new; bad = 0;
    for (int e = 2; e <= 3; e++) begin
      cnt.delete(); p.k = 190 + e; front = 0;
      repeat (90) begin
        int q[$], key, at;
        if (!p.randomize()) bad++;
        q.delete(); foreach (p.a[i]) q.push_back(p.a[i]); q.sort();
        key = q[19] * 10000 + q[18] * 100 + q[17]; cnt[key]++;
        at = 0; foreach (p.a[i]) if (p.a[i] == q[19]) at = i;
        if (at < 10) front++;
      end
      if (cnt.num() != e) bad++;
      foreach (cnt[c]) if (cnt[c] < (e == 2 ? 24 : 12)) bad++;
      if (front < 24 || front > 66) bad++;
      $display("smallest sum + %0d: %0d sets %s", e, cnt.num(), bad ? "FAIL" : "PASS"); bad = 0;
    end
    p.narrow = 1; p.k = 190 + 2;
    repeat (120) begin if (!p.randomize() || p.a[0] > 3) bad++; else low[p.a[0]]++; end
    foreach (low[v]) if (low[v] < 12) bad++;
    $display("narrow element %s", bad ? "FAIL" : "PASS");
  end
endmodule
