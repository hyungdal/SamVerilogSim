// 함수 인자 단계가 있는 큰 합의 분포(세션 43, 18.5.12): 인자인 원소는 나머지 원소보다 먼저 정하므로 제 범위에서 고르게 나오고(원소 하나만 앞쪽인 solve-before와 같다),
// 인자가 아닌 원소는 평균 둘레에 몰린다. 원소 전부가 인자면 순서가 없을 때처럼 모두 평균 둘레에 퍼진다(먼저 고른 원소가 합을 다 가져가지 않는다).
// 4비트 원소 64개, 합 128(평균 2): 8 이상인 값은 고르게 뽑으면 절반, 평균 둘레로 뽑으면 드물다. 인자 단계를 무시하고 마디부터 굳히는 변이를 잡는다.
class A;
  rand bit [3:0] a[64]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 128; m == f(a[5]); }
endclass
class B;
  rand bit [3:0] a[64]; rand int b[64];
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 128; foreach (b[i]) b[i] == f(a[i]); }
endclass
module top;
  initial begin
    A x; B y; int bad, hi5, hi6, lo5, hiAll, zero, s;
    x = new; bad = 0; hi5 = 0; hi6 = 0; lo5 = 0;
    repeat (400) begin
      if (!x.randomize()) bad++; s = 0; foreach (x.a[i]) s += x.a[i]; if (s != 128 || x.m != x.a[5] + 1) bad++;
      if (x.a[5] >= 8) hi5++; if (x.a[5] < 4) lo5++; if (x.a[6] >= 8) hi6++; end
    $display("constraints hold %s", bad ? "FAIL" : "PASS");
    $display("the argument is uniform over its range %s", hi5 >= 150 && hi5 <= 250 && lo5 >= 60 && lo5 <= 140 ? "PASS" : "FAIL");
    $display("another element stays near the mean %s", hi6 <= 40 ? "PASS" : "FAIL");
    y = new; bad = 0; hiAll = 0; zero = 0;
    repeat (100) begin
      if (!y.randomize()) bad++; s = 0; foreach (y.a[i]) begin s += y.a[i]; if (y.b[i] != y.a[i] + 1) bad++; if (y.a[i] >= 8) hiAll++; if (y.a[i] == 0) zero++; end
      if (s != 128) bad++; end
    $display("all elements as arguments hold %s", bad ? "FAIL" : "PASS");
    $display("all elements as arguments spread %s", hiAll <= 640 && zero <= 3200 ? "PASS" : "FAIL");
  end
endmodule
