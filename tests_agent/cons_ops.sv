// 제약 식의 연산자(IEEE 1800-2017 18.5.1~18.5.6): 제약을 푼 뒤 같은 식을 다시 계산해 본다. 출력은 난수열과 무관하다.
typedef enum bit [2:0] { RED = 1, GREEN = 2, BLUE = 5 } color_t;
class Ops;
  rand bit [7:0] a, b, c;
  rand bit signed [7:0] s, t;
  rand int i, j;
  rand bit [3:0] sh;
  rand bit [99:0] wide;
  rand color_t col;
  rand bit [15:0] w16;
  rand longint li;
  int mode = 0;
  constraint c_arith {
    mode == 0 -> a + b == 8'd200 && a > b;
    mode == 1 -> a * b == 8'd120 && a > 1 && b > 1;
    mode == 2 -> i / 7 == 13 && i % 7 == 3;
    mode == 3 -> s * t == -8'sd24 && s > 0;
    mode == 4 -> (i - j == 1000) && i > 0 && j > 0 && i < 5000;
    mode == 5 -> s / t == -3 && s % t == -2;
    mode == 6 -> (a << sh) == 8'h80 && sh > 2;
    mode == 7 -> (s >>> sh) == -8'sd2 && sh == 3;
    mode == 8 -> (a >> sh) == 8'h03 && sh == 4;
    mode == 9 -> (a & b) == 8'h0f && (a | b) == 8'hff && (a ^ c) == 8'h55;
    mode == 10 -> ~a == 8'h3c && -b == 8'd3 && (c ~^ a) == 8'hf0;
    mode == 11 -> &a[3:0] && |b[7:6] && ^c && ~&a && ~|b[3:0] && ~^c[1:0];
    mode == 12 -> {a, b} == 16'hbeef && {2{c[3:0]}} == 8'h77;
    mode == 13 -> (a > 100 ? b : c) == 8'd42 && a > 100 && c != 42;
    mode == 14 -> wide[99:96] == 4'ha && wide[3:0] == 4'h5 && wide > 100'h0 && wide[50] == 1;
    mode == 15 -> col != RED && col != BLUE;
    mode == 16 -> !(a inside {[0:253]}) && b inside {3, 5, [10:12]} && b != 3 && b != 5 && b != 11;
    mode == 17 -> i ** 2 == 144 && i < 0;
    mode == 18 -> w16 % 16'd1000 == 16'd999 && w16 > 16'd60000;
    mode == 19 -> $countones(a) == 3 && $onehot(b) && $onehot0(c) && c != 0 && a < 20;
    mode == 20 -> li * 3 == 64'd3000000000000 ;
    mode == 21 -> (a == 5) <-> (b == 9); 
    mode == 21 -> b == 9;
    mode == 22 -> a - b == 8'd255 && a < 10;
    mode == 23 -> signed'(a) < -100 && s < t && t < -120;
    mode == 24 -> i == -j && i > 100 && i < 110;
    mode == 25 -> (a || b) && !a;
    mode == 26 -> a / b == 8'd7 && a % b == 8'd1 && b > 20;
  }
endclass
module t;
  Ops o = new; int fails = 0;
  task chk(int m, bit ok); if (!ok) begin fails++; $display("mode %0d BAD: a=%0d b=%0d c=%0d s=%0d t=%0d i=%0d j=%0d sh=%0d col=%0d w16=%0d li=%0d wide=%h", m, o.a, o.b, o.c, o.s, o.t, o.i, o.j, o.sh, o.col, o.w16, o.li, o.wide); end endtask
  initial begin
    for (int m = 0; m <= 26; m++) begin
      o.mode = m;
      repeat (5) begin
        if (!o.randomize()) begin fails++; $display("mode %0d: randomize failed", m); break; end
        case (m)
          0: chk(m, o.a + o.b == 8'd200 && o.a > o.b);
          1: chk(m, o.a * o.b == 8'd120 && o.a > 1 && o.b > 1);
          2: chk(m, o.i / 7 == 13 && o.i % 7 == 3);
          3: chk(m, o.s * o.t == -8'sd24 && o.s > 0);
          4: chk(m, (o.i - o.j == 1000) && o.i > 0 && o.j > 0 && o.i < 5000);
          5: chk(m, o.s / o.t == -3 && o.s % o.t == -2);
          6: chk(m, (o.a << o.sh) == 8'h80 && o.sh > 2);
          7: chk(m, (o.s >>> o.sh) == -8'sd2 && o.sh == 3);
          8: chk(m, (o.a >> o.sh) == 8'h03 && o.sh == 4);
          9: chk(m, (o.a & o.b) == 8'h0f && (o.a | o.b) == 8'hff && (o.a ^ o.c) == 8'h55);
          10: chk(m, ~o.a == 8'h3c && -o.b == 8'd3 && (o.c ~^ o.a) == 8'hf0);
          11: chk(m, &o.a[3:0] && |o.b[7:6] && ^o.c && ~&o.a && ~|o.b[3:0] && ~^o.c[1:0]);
          12: chk(m, {o.a, o.b} == 16'hbeef && {2{o.c[3:0]}} == 8'h77);
          13: chk(m, (o.a > 100 ? o.b : o.c) == 8'd42 && o.a > 100 && o.c != 42);
          14: chk(m, o.wide[99:96] == 4'ha && o.wide[3:0] == 4'h5 && o.wide[50] == 1);
          15: chk(m, o.col == GREEN);
          16: chk(m, o.a >= 254 && (o.b == 10 || o.b == 12));
          17: chk(m, o.i ** 2 == 144 && o.i < 0);
          18: chk(m, o.w16 % 16'd1000 == 16'd999 && o.w16 > 16'd60000);
          19: chk(m, $countones(o.a) == 3 && $onehot(o.b) && $onehot(o.c) && o.a < 20);
          20: chk(m, o.li * 3 == 64'd3000000000000);
          21: chk(m, o.a == 5 && o.b == 9);
          22: chk(m, o.a - o.b == 8'd255 && o.a < 10);
          23: chk(m, signed'(o.a) < -100 && o.s < o.t && o.t < -120);
          24: chk(m, o.i == -o.j && o.i > 100 && o.i < 110);
          25: chk(m, o.a == 0 && o.b != 0);
          26: chk(m, o.a / o.b == 8'd7 && o.a % o.b == 8'd1 && o.b > 20);
        endcase
      end
    end
    $display("fails=%0d", fails);
  end
endmodule
