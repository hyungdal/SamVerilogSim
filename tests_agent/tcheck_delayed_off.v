// -gspecify가 없으면 체크는 돌지 않고 지연 신호는 원래 신호를 그대로 잇는다(31.9). 모듈은 tcheck_delayed.v와 같다
module early(input clk, d, output reg q);   // 구간 (10, 31): clk를 11 늦춘다
  wire dc, dd; reg n = 0; integer c = 0;
  specify $setuphold(posedge clk, d, -10, 31, n, , , dc, dd); endspecify
  always @(posedge dc) q <= dd;
  always @(n) c = c + 1;
endmodule
module late(input clk, d, output reg q);    // 구간 (-20, -12): d를 13 늦춘다
  wire dc, dd; reg n = 0; integer c = 0;
  specify $setuphold(posedge clk, d, 20, -12, n, , , dc, dd); endspecify
  always @(posedge dc) q <= dd;
  always @(n) c = c + 1;
endmodule
module rst(input clk, r, output reg q);     // recovery 15, removal -5: 구간 (5, 15). r을 6 늦춘다
  wire dc, dr; reg n = 0; integer c = 0;
  specify $recrem(posedge r, posedge clk, 15, -5, n, , , dr, dc); endspecify
  always @(posedge dc or negedge dr) if (!dr) q <= 0; else q <= 1;
  always @(n) c = c + 1;
endmodule
module stage(input clk, d, a, b, output reg q);   // clk와 d를 똑같이 4 늦춘다. 같은 clk로 바뀐 d는 클록보다 늦게 와야 한다
  wire dc, da, db, dd; reg n = 0;
  specify $setuphold(posedge clk, a, -3, 10, n, , , dc, da); $setuphold(posedge b, d, 10, -3, n, , , db, dd); endspecify
  always @(posedge dc) q <= dd;
endmodule
module clash(input clk, d, e);   // 함께 풀 수 없다(clk >= d + 11, e >= clk + 6, d >= e - 11). 절댓값이 가장 작은 -5를 0으로 바꾸면 clk와 e를 11 늦춰 풀린다
  wire dc, dd, de; reg n = 0;
  specify $setuphold(posedge clk, d, -10, 20, n, , , dc, dd); $setuphold(posedge clk, e, 20, -5, n, , , dc, de); $setuphold(posedge e, d, 5, 12, n, , , de, dd); endspecify
  always @(de) $display("clash de=%b at %0t", de, $time);
  always @(dc) $display("clash dc=%b at %0t", dc, $time);
  always @(dd) $display("clash dd=%b at %0t", dd, $time);
endmodule
module bits(input clk, input [3:0] d);   // 비트마다 지연이 다르다. 지연 신호는 비트를 나눠 이어도 된다
  wire dc; wire [3:0] dd; reg n = 0;
  specify $setuphold(posedge clk, d[0], 5, -1, n, , , dc, dd[0]); $setuphold(posedge clk, d[3:1], 9, -7, n, , , dc, dd[3:1]); endspecify
  always @(dd) $display("bits dd=%b at %0t", dd, $time);
endmodule
module tb;
  reg clk = 0, d = 0, r = 0, cc = 0, cd = 0, ce = 0, bc = 0; reg [3:0] bd = 0; wire qe, ql, qr, q2; reg q1 = 0, src = 0; integer x, ce0, cl0, cr0;
  early e(clk, d, qe); late l(clk, d, ql); rst s(clk, r, qr);
  always @(posedge clk) q1 <= src;
  stage g(clk, q1, 1'b0, 1'b0, q2); clash h(cc, cd, ce); bits b(bc, bd);
  task show(input q, input integer c); if (c) $write("violation*%0d", c); else $write("q=%b", q); endtask   // 위반이면 잡히는 값은 정해져 있지 않다
  task run(input integer x);   // d는 clk보다 x 뒤에 0에서 1로, r은 clk보다 x 앞에 0에서 1로
    begin
      d = 0; r = 0; #100 clk = 1; #100 clk = 0; #100 ce0 = e.c; cl0 = l.c; cr0 = s.c;
      fork #100 clk = 1; #(100 + x) d = 1; #(100 - x) r = 1; join
      #60 $write("x=%0d early ", x); show(qe, e.c - ce0); $write(", late "); show(ql, l.c - cl0); $write(", reset "); show(qr, s.c - cr0); $display;
      clk = 0; #100;
    end
  endtask
  initial begin
    #1 cd = 1; #50 cc = 1; #50 ce = 1; #50 cd = 0; #1 bd = 4'b1111; #50;
    run(-20); run(-19); run(-13); run(-12); run(4); run(5); run(6); run(10); run(11); run(14); run(15); run(30); run(31);
    src = 1; #10 clk = 1; #50 $display("shift q1=%b q2=%b", q1, q2); clk = 0; #10 clk = 1; #50 $display("shift q1=%b q2=%b", q1, q2);
  end
endmodule
