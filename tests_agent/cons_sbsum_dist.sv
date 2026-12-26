// solve-before가 있는 큰 합의 분포(세션 40). 먼저 정할 변수는 합의 값을 고르기 전에 제 값 가운데서 고르게 뽑혀야 한다(18.5.10):
// (1) `solve m before t`: m이 0일 때의 해는 다른 값일 때보다 훨씬 적지만 m은 네 값이 고르게 나온다. 순서가 없으면 0은 거의 나오지 않는다.
// (2) `solve t before a`: 합의 값 t는 구간에서 고르게 나온다. 순서가 없으면 해가 많은 쪽(평균에 가까운 끝)에 몰린다.
// (3) 먼저 정한 뒤의 원소는 0과 큰 값으로 쏠리지 않고 평균 둘레에 퍼진다(마디 먼저 굳히기를 쓴다는 뜻이다. 전의 방식은 먼저 고른 원소가 합을 다 가져갔다).
// 횟수는 넉넉한 구간으로만 본다(난수열이 달라져도 통과한다).
class M;
  rand bit [3:0] a[64]; rand bit [1:0] m; rand int t;
  constraint c { a.sum() with (int'(item)) == t; m == 0 -> t < 100; solve m before t; }
endclass
class U;
  rand bit [3:0] a[64]; rand int t;
  constraint c { a.sum() with (int'(item)) == t; t inside {[200:399]}; solve t before a; }
endclass
class V;
  rand bit [3:0] a[64]; rand int t;
  constraint c { a.sum() with (int'(item)) == t; t inside {[200:399]}; }
endclass
module top;
  initial begin
    M m; U u; V v; int cnt[4], low, n, bad, ends, mid;
    m = new; bad = 0;
    repeat (400) begin if (!m.randomize()) bad++; cnt[m.m]++; if (m.m == 0 && m.t >= 100) bad++; end
    foreach (cnt[i]) if (cnt[i] < 60 || cnt[i] > 140) bad++;
    $display("head is uniform although one value has few solutions %s", bad ? "FAIL" : "PASS");

    u = new; bad = 0; low = 0; ends = 0; mid = 0; n = 0;
    repeat (300) begin
      if (!u.randomize()) bad++; if (u.t < 300) low++;
      foreach (u.a[i]) begin n++; if (u.a[i] == 0 || u.a[i] == 15) ends++; else if (u.a[i] >= 2 && u.a[i] <= 8) mid++; end end
    $display("sum value first: uniform over its range %s", !bad && low >= 110 && low <= 190 ? "PASS" : "FAIL");
    $display("elements spread around the mean %s", 10 * ends < 3 * n && 10 * mid > 4 * n ? "PASS" : "FAIL");

    v = new; bad = 0; low = 0;   // 순서가 없으면 합은 해가 많은 쪽(평균 480에 가까운 399 쪽)에 몰린다
    repeat (100) begin if (!v.randomize()) bad++; if (v.t < 300) low++; end
    $display("without the ordering the sum leans to the mean %s", !bad && low <= 5 ? "PASS" : "FAIL");
  end
endmodule
