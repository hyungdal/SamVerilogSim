// 제약 풀이의 기본(IEEE 1800-2017 18.5): 식 제약, inside, ->, 풀 수 없으면 0, randomize() with, randomize(null).
// 출력은 난수열과 무관하다. 값이 제약에 맞는지와 가능한 값이 고루 나오는지만 본다.
class P;
  rand bit [7:0] a, b;
  rand int x;
  rand bit [3:0] k;
  int limit = 20;
  constraint c1 { a < b; b <= limit; }
  constraint c2 { x inside {[-5:5]}; x != 0; }
  constraint c3 { (k == 3) -> (a == 1); k[0] == 1; }
endclass
module t;
  P p = new;
  int kk[16], xs[11], miss = 0, oa, ob;
  initial begin
    for (int i = 0; i < 400; i++) begin
      if (!p.randomize()) begin $display("FAIL randomize"); $finish; end
      if (!(p.a < p.b && p.b <= 20 && p.x >= -5 && p.x <= 5 && p.x != 0 && p.k[0] == 1 && (p.k != 3 || p.a == 1))) begin $display("BAD a=%0d b=%0d x=%0d k=%0d", p.a, p.b, p.x, p.k); $finish; end
      kk[p.k]++; xs[p.x + 5]++;
    end
    // 400번이면 홀수 k 여덟 가지와 x 열 가지가 모두 나와야 한다
    for (int i = 0; i < 16; i++) if ((kk[i] != 0) != (i % 2 == 1)) miss++;
    for (int i = 0; i < 11; i++) if ((xs[i] != 0) != (i != 5)) miss++;
    $display("constraints hold, missing values: %0d", miss);
    // 풀 수 없으면 0을 돌려주고 값은 그대로 둔다 (18.6.1)
    p.limit = 0; oa = p.a; ob = p.b;
    $display("unsat: %0d kept=%0d", p.randomize(), p.a == oa && p.b == ob);
    $display("with unsat: %0d", p.randomize() with { limit == 0 -> a == 7; b == 9; limit == 9; });
    p.limit = 30;
    if (p.randomize() with { a == 25; }) $display("a=%0d b in range=%0d", p.a, p.b > 25 && p.b <= 30);
    // randomize(null)은 값을 바꾸지 않고 지금 값이 제약에 맞는지만 본다 (18.11.1)
    oa = p.a;
    $display("check: %0d %0d kept=%0d", p.randomize(null), p.randomize(null) with { a == 0; }, p.a == oa);
  end
endmodule
