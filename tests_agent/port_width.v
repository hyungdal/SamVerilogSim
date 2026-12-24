// 폭이 다른 포트 연결: 자르기와 확장, 안에서 구동하는 input은 inout처럼 동작
module sub(output [3:0] o, output signed [3:0] so, input [7:0] i, input signed [7:0] si);
  assign o = ~i[3:0]; assign so = si[3:0]; initial #1 $display("%b %b", i, si); endmodule
module pd(input x); pulldown (x); initial #1 $display("x=%b", x); endmodule
module cp(input [1:0] o, output [1:0] i); assign o = i; endmodule
module t;
  reg [3:0] a = 4'b1010; reg signed [3:0] b = 4'b1001; wire [7:0] o1; wire signed [7:0] o2; wire [1:0] o3, o4; wire y, z;
  sub s1(o1, o2, a, b); sub s2(o3, o4, a, b); pd p1(y); pd p2({z}); pd p3(1'b1);
  wire [0:0] i1 = 1; wire [2:0] i3 = 6; wire [1:0] q1, q3; cp c1(q1, i1); cp c3(q3, i3);
  initial #2 $display("%b %b %b %b %b %b %b %b", o1, o2, o3, o4, y, z, q1, q3);
endmodule
