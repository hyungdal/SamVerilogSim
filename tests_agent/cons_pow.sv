// 제약 안의 `**`에서 지수가 난수인 경우 (11.4.3, 표 11-4). 지수는 자기 폭으로, 밑은 문맥의 폭으로 계산한다.
// 음수 지수: 밑이 0이면 x(해가 아니다), 1이면 1, 부호 있는 -1이면 지수의 홀짝에 따라 -1이나 1, 그 밖에는 0.
class P1;   // 지수를 구한다
  rand bit [4:0] n; rand bit [15:0] v;
  constraint c { v == 16'd3 ** n; v > 100; v < 1000; }   // 3**5 = 243, 3**6 = 729
endclass
class P2;   // 밑을 구한다
  rand bit [7:0] x; rand bit [1:0] e;
  constraint c { x ** e == 8'd125; }   // 5**3. 8비트에서 125**1도 답이다
endclass
class P3;   // 둘 다 난수: 2의 거듭제곱 한 개
  rand bit [3:0] b; rand bit [3:0] e; rand bit [7:0] r;
  constraint c { r == b ** e; r == 8'd64; }   // 넘침: b**e는 4비트 식이 아니라 8비트 문맥에서 계산된다. 2**6, 4**3, 8**2, 그리고 넘쳐서 64가 되는 것들
endclass
class P4;   // 음수 지수
  rand bit signed [3:0] b; rand bit signed [2:0] e; rand bit signed [3:0] r;
  constraint c { e < 0; r == b ** e; }
endclass
class P5;   // 0의 음수 제곱은 x라서 해가 아니다
  rand bit signed [2:0] e; bit [3:0] z = 0; rand bit ok;
  constraint c { (z ** e == 0) == ok; }   // e > 0이면 0, e == 0이면 1, e < 0이면 x
endclass
class P6;   // 큰 지수: 짝수 밑은 0, 홀수 밑은 주기를 돈다
  rand bit [31:0] e; rand bit [7:0] b; rand bit [7:0] r;
  constraint c { e > 1000; r == b ** e; b inside {2, 3, 255}; }
endclass
class P7;   // 지수가 식이고 조건 안에 있다
  rand bit [2:0] a, c; rand int s;
  constraint cc { s == 2 ** (a + c); a > c; if (a == 7) s > 1000; }   // a + c는 3비트로 접힌다
endclass
class P8;   // 풀 수 없다: 2**n은 3의 배수가 아니다
  rand bit [3:0] n; rand bit [7:0] q;
  constraint c { 16'd2 ** n == 16'd3 * q; q > 0; }
endclass

module t;
  int fails = 0;
  P1 p1 = new; P2 p2 = new; P3 p3 = new; P4 p4 = new; P5 p5 = new; P6 p6 = new; P7 p7 = new; P8 p8 = new;
  int seen[int];
  initial begin
    seen.delete();
    repeat (40) begin
      if (!p1.randomize()) fails++; begin int key; key = p1.n; seen[key] = 1; end
      if (!(p1.n inside {5, 6}) || p1.v != 16'd3 ** p1.n) begin fails++; $display("P1 n=%0d v=%0d", p1.n, p1.v); end
    end
    if (seen.size() != 2) begin fails++; $display("P1 saw %0d exponents", seen.size()); end

    seen.delete();
    repeat (40) begin
      if (!p2.randomize()) fails++; begin int key; key = p2.x; seen[key] = 1; end
      if (p2.x ** p2.e != 8'd125) begin fails++; $display("P2 x=%0d e=%0d", p2.x, p2.e); end
    end
    if (!seen.exists(5) || !seen.exists(125)) begin fails++; $display("P2 bases %p", seen); end

    seen.delete();
    repeat (200) begin
      bit [7:0] w;
      if (!p3.randomize()) fails++; w = p3.b ** p3.e; begin int key; key = p3.b; seen[key] = 1; end
      if (w != 64 || p3.r != 64) begin fails++; $display("P3 b=%0d e=%0d r=%0d", p3.b, p3.e, p3.r); end
    end
    if (!seen.exists(2) || !seen.exists(4) || !seen.exists(8)) begin fails++; $display("P3 bases %p", seen); end

    seen.delete();
    repeat (200) begin
      bit signed [3:0] w;
      if (!p4.randomize()) fails++; w = p4.b ** p4.e; begin int key; key = p4.b; seen[key] = 1; end
      if (p4.b == 0 || p4.e >= 0 || p4.r !== w) begin fails++; $display("P4 b=%0d e=%0d r=%0d", p4.b, p4.e, p4.r); end
      if (p4.b == 1 && p4.r != 1) fails++;
      if (p4.b == -1 && p4.r != (p4.e[0] ? -1 : 1)) fails++;
      if (p4.b != 1 && p4.b != -1 && p4.r != 0) fails++;
    end
    if (seen.size() != 15) begin fails++; $display("P4 saw %0d bases", seen.size()); end

    seen.delete();
    repeat (60) begin
      if (!p5.randomize()) fails++; begin int key; key = p5.e; seen[key] = 1; end
      if (p5.e < 0 || p5.ok != (p5.e > 0)) begin fails++; $display("P5 e=%0d ok=%0d", p5.e, p5.ok); end
    end
    if (seen.size() != 4) begin fails++; $display("P5 saw %0d exponents", seen.size()); end

    seen.delete();
    repeat (60) begin
      bit [7:0] w;
      if (!p6.randomize()) fails++; w = p6.b ** p6.e; begin int key; key = p6.b; seen[key] = 1; end
      if (p6.e <= 1000 || p6.r != w) begin fails++; $display("P6 b=%0d e=%0d r=%0d", p6.b, p6.e, p6.r); end
      if (p6.b == 2 && p6.r != 0) fails++;
      if (p6.b == 255 && p6.r != (p6.e[0] ? 255 : 1)) fails++;
    end
    if (seen.size() != 3) begin fails++; $display("P6 saw %0d bases", seen.size()); end

    repeat (60) begin
      bit [2:0] k;
      if (!p7.randomize()) fails++; k = p7.a + p7.c;
      if (p7.s != 2 ** k || p7.a <= p7.c || p7.a == 7) begin fails++; $display("P7 a=%0d c=%0d s=%0d", p7.a, p7.c, p7.s); end
    end

    if (p8.randomize()) begin fails++; $display("P8 n=%0d q=%0d", p8.n, p8.q); end
    if (p1.randomize() with { n == 7; }) begin fails++; $display("P1 with n == 7"); end
    if (!p1.randomize() with { n == 6; } || p1.v != 729) fails++;
    $display("fails=%0d", fails);
  end
endmodule
