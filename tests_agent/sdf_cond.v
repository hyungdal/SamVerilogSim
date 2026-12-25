// args: -g2012 -gspecify
// SDF COND: 같은 조건의 경로에만 적용한다(32.4.1). 상수는 표기만 다르면 같고 폭이 다르면 다르다. 이스케이프 이름, 구문 오류에서의 복구
`timescale 1ns/1ps
module c(input A, E, F, input [1:0] V, input \a.b , \wire , \E==1'b1 , \p.q , output [15:0] Z);
  assign Z = {15'd0, A} * 16'hffff; assign Z[15] = \p.q ;
  specify
    if (E == 1'h1) (A => Z[0]) = 50;          if (V == 2'b01) (A => Z[1]) = 50;
    if (V == 2'b01) (A => Z[2]) = 50;         if (V) (A => Z[3]) = 50;
    if (V[0] == 1'b1) (A => Z[4]) = 50;       if (~F == 1'b1) (A => Z[5]) = 50;
    if (!(~E == 1)) (A => Z[6]) = 50;         if (\E==1'b1 ) (A => Z[7]) = 50;
    if (E && !F) (A => Z[8]) = 50;            if (E && (F || V[0])) (A => Z[9]) = 50;
    if (\a.b ) (A => Z[10]) = 50;             if (\wire ) (A => Z[11]) = 50;
    if (E == 1) (A => Z[12]) = 50;            if (E ? !F : F) (A => Z[13]) = 50;
    if (E === 1'b1) (A => Z[14]) = 50;        (\p.q => Z[15]) = 50;
  endspecify
endmodule
module buff(input A, output Z); assign Z = A; specify (A => Z) = 50; endspecify endmodule
module t;
  reg A = 0; wire [15:0] Z; wire [3:0] Y; c u(A, 1'b1, 1'b0, 2'b01, 1'b1, 1'b1, 1'b1, A, Z);
  buff b0(A, Y[0]), b1(A, Y[1]), b2(A, Y[2]), b3(A, Y[3]);
  genvar i; for (i = 0; i < 16; i = i + 1) always @(posedge Z[i]) $display("Z[%0d] %0t", i, $time - 100);
  for (i = 0; i < 4; i = i + 1) always @(posedge Y[i]) $display("b%0d %0t", i, $time - 100);
  initial begin
    $timeformat(-9, 0, "", 0); $sdf_annotate("tests_agent/sdf_cond.sdf", t); $sdf_annotate("tests_agent/sdf_syntax.sdf", t); $sdf_annotate("tests_agent/sdf_cut.sdf", t);
    #100 A = 1; #100 $finish(0);
  end
endmodule
