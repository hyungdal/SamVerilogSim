// 항이 원소의 식인 합의 실패와, 나눠 펴지 않는 꼴(세션 45). 풀 수 없는 것: 나머지가 안 맞는 목표(`3 * item - 1`의 합은 3의 배수 - n), 범위 밖의 목표,
// 다른 제약과 부딪히는 합, 식의 상수가 x인 경우. 나눠 펴지 않고 전처럼 푸는 꼴도 답은 맞아야 한다: 난수가 든 부분식이 둘(`item * item - item`),
// 자리마다 곱하는 수가 다른 식, 조건의 두 갈래가 모두 난수(`item.index % 2 ? item : -item`), 난수 조건, 나눗셈·시프트가 낀 식, 다른 난수 변수를 더한 식.
class U #(int M = 0);
  rand int b[100]; int t; logic [31:0] xk;
  constraint r { foreach (b[i]) b[i] inside {[-9:20]}; }
  constraint c {
    if (M == 0) b.sum() with (3 * item - 1) == t;
    if (M == 1) { b.sum() with (item - 1) == t; b[7] == 21; }
    if (M == 2) { b.sum() with (item - 1) == t; b.sum() with (1 - item) == t; }
    if (M == 3) b.sum() with (item + xk) == t;
  }
endclass
class Small #(int M = 0);   // 원소가 적어 전의 방식으로도 금방 풀린다
  rand bit signed [4:0] b[6]; rand bit signed [2:0] y; int t;
  constraint c {
    if (M == 0) b.sum() with (int'(item) * item - item) == t;
    if (M == 1) b.sum() with (int'(item) * item.index) == t;
    if (M == 2) b.sum() with (item.index % 2 ? int'(item) : -int'(item)) == t;
    if (M == 3) b.sum() with (item > 3 ? int'(item) - 1 : 0) == t;
    if (M == 4) b.sum() with ((int'(item) - 1) / 2 + (item << 1)) == t;
    if (M == 5) b.sum() with (int'(item) - y) == t;
  }
  function int f(int x, int i);
    case (M) 0: return x * x - x; 1: return x * i; 2: return i % 2 ? x : -x; 3: return x > 3 ? x - 1 : 0; 4: return (x - 1) / 2 + (x << 1); default: return x - y; endcase
  endfunction
  function int ok(); int s = 0; foreach (b[i]) s += f(b[i], i); return s == t; endfunction
endclass
module top;
  U #(0) u0 = new; U #(1) u1 = new; U #(2) u2 = new; U #(3) u3 = new;
  Small #(0) s0 = new; Small #(1) s1 = new; Small #(2) s2 = new; Small #(3) s3 = new; Small #(4) s4 = new; Small #(5) s5 = new; int bad;
  initial begin
    bad = 0; u0.t = 501; if (u0.randomize()) bad++; u0.t = 500; if (!u0.randomize()) bad++; u0.t = 499; if (u0.randomize()) bad++;
    $display("remainder does not match %s", bad ? "FAIL" : "PASS");
    bad = 0; u0.t = 3 * 2000 - 100 + 3; if (u0.randomize()) bad++; u0.t = 3 * -900 - 100 - 3; if (u0.randomize()) bad++;
    u0.t = 3 * 2000 - 100; if (!u0.randomize()) bad++; foreach (u0.b[i]) if (u0.b[i] != 20) bad++;
    $display("target out of range %s", bad ? "FAIL" : "PASS");
    bad = 0; u1.t = 300; if (u1.randomize()) bad++;
    u2.t = 5; if (u2.randomize()) bad++; u2.t = 0; if (!u2.randomize()) bad++;   // Σ(b - 1) = t = -Σ(b - 1)이면 t는 0뿐이다
    $display("conflict with another constraint %s", bad ? "FAIL" : "PASS");
    bad = 0; u3.t = 300; u3.xk = 'x; if (u3.randomize()) bad++; u3.xk = 32'bx1; if (u3.randomize()) bad++; u3.xk = 1; if (!u3.randomize()) bad++;
    $display("x in the constant %s", bad ? "FAIL" : "PASS");
    bad = 0; s0.t = 60; repeat (3) if (!s0.randomize() || !s0.ok()) bad++; s0.t = 6 * 272 + 2; if (s0.randomize()) bad++;   // 한 항은 많아야 (-16) * (-16) + 16 = 272다
    $display("two random parts %s", bad ? "FAIL" : "PASS");
    bad = 0; s1.t = 37; repeat (3) if (!s1.randomize() || !s1.ok()) bad++; s1.t = 15 * 15 + 1; if (s1.randomize()) bad++;
    $display("coefficient that differs per element %s", bad ? "FAIL" : "PASS");
    bad = 0; s2.t = -90; repeat (2) if (!s2.randomize() || !s2.ok()) bad++; s2.t = 7; repeat (2) if (!s2.randomize() || !s2.ok()) bad++; s2.t = 94; if (s2.randomize()) bad++;
    $display("both branches random %s", bad ? "FAIL" : "PASS");
    bad = 0; s3.t = 30; repeat (3) if (!s3.randomize() || !s3.ok()) bad++; s3.t = 2; if (s3.randomize()) bad++;   // 한 항은 0이거나 3 이상이다
    $display("random condition %s", bad ? "FAIL" : "PASS");
    bad = 0; s4.t = 11; repeat (3) if (!s4.randomize() || !s4.ok()) bad++;
    $display("division and shift %s", bad ? "FAIL" : "PASS");
    bad = 0; s5.t = 20; repeat (3) if (!s5.randomize() || !s5.ok()) bad++; s5.t = 6 * 15 + 6 * 4 + 1; if (s5.randomize()) bad++;
    $display("another random variable in the expression %s", bad ? "FAIL" : "PASS");
  end
endmodule
