// 큰 합 제약에서 마디(부분합)를 원소보다 먼저 굳히는 풀이(DESIGN.md "마디 먼저 굳히기")의 기본 동작.
// 합이 맞는지, 호출마다 답이 달라지는지, 값이 한쪽 끝(0과 255)으로 쏠리지 않고 평균 둘레에 퍼지는지를 본다.
// 고치기 전 빌드는 먼저 고른 원소가 합을 다 가져가 나머지가 0이 되므로 퍼짐 검사에서 걸린다(시간도 호출당 3초라 시간 안에 끝나지 않는다).
class B;
  rand bit [7:0] a[1024]; int t;
  constraint c { a.sum() with (int'(item)) == t; }
endclass
class Q;   // 원소가 큐이고 합이 상수
  rand byte unsigned q[$];
  constraint z { q.size() == 600; }
  constraint c { q.sum() with (int'(item)) == 30000; }
endclass
module top;
  initial begin
    B b; Q q; int bad, s, zero, big, diff, prev[1024], lo, hi;
    b = new; bad = 0; diff = 0; zero = 0; big = 0;
    b.t = 16000;   // 평균 15.6
    repeat (3) begin
      if (!b.randomize()) bad++;
      s = 0; foreach (b.a[i]) begin s += b.a[i]; if (b.a[i] == 0) zero++; if (b.a[i] > 150) big++; if (b.a[i] != prev[i]) diff++; prev[i] = b.a[i]; end
      if (s != 16000) bad++;
    end
    $display("sum 16000 %s", bad ? "FAIL" : "PASS");
    $display("answers differ %s", diff > 3 * 1024 / 2 ? "PASS" : "FAIL");
    // 고르게 나눠 가지면 0은 드물고 150을 넘는 값은 거의 없다. 먼저 고른 원소가 다 가져가면 0이 대부분이다
    $display("spread %s", zero < 3 * 300 && big < 3 * 10 ? "PASS" : "FAIL");

    bad = 0; b.t = 100000; lo = 0; hi = 0;   // 평균 97.7
    repeat (2) begin
      if (!b.randomize()) bad++;
      s = 0; foreach (b.a[i]) begin s += b.a[i]; if (b.a[i] < 20) lo++; if (b.a[i] > 235) hi++; end
      if (s != 100000) bad++;
    end
    $display("sum 100000 %s", bad ? "FAIL" : "PASS");
    $display("spread %s", lo < 2 * 300 && hi < 2 * 100 ? "PASS" : "FAIL");

    bad = 0; b.t = 100;   // 거의 모두 0이어야 하는 합
    if (!b.randomize()) bad++;
    s = 0; zero = 0; foreach (b.a[i]) begin s += b.a[i]; if (b.a[i] == 0) zero++; end
    if (s != 100 || zero < 924) bad++;
    $display("sum 100 %s", bad ? "FAIL" : "PASS");

    q = new; bad = 0; zero = 0;
    repeat (2) begin
      if (!q.randomize()) bad++;
      s = 0; foreach (q.q[i]) begin s += q.q[i]; if (q.q[i] == 0) zero++; end
      if (s != 30000 || q.q.size() != 600) bad++;
    end
    $display("queue %s", bad || zero > 2 * 200 ? "FAIL" : "PASS");
  end
endmodule
