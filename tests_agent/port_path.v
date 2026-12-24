// args: -g2012 -gspecify
// 모듈 경로 지연: 전체·병렬 연결, 상승/하강/z 지연, 조건, 에지
`timescale 1ns/1ps
module g(output o, p, input a, b, s); assign o = s ? a : b; assign p = a & b;
  specify (a => o) = (2, 3); (b => o) = 4; if (s) (a => p) = 5; if (!s) (a => p) = 6; (b *> p) = (1, 2); endspecify endmodule
module ff(output reg q, input c, d); always @(posedge c) q <= d; specify (posedge c => (q +: d)) = (3, 4); endspecify endmodule
module tb(output y, input a, e); bufif1 (y, a, e); specify (a => y) = 1; (e => y) = (2, 3, 4); endspecify endmodule
module t;
  reg a = 0, b = 0, s = 0, c = 0, e = 0; wire o, p, q, y;
  g u(o, p, a, b, s); ff f(q, c, a); tb z(y, a, e);
  initial begin
    $monitor("%0t %b %b %b %b", $realtime, o, p, q, y);
    #20 a = 1; #20 s = 1; #20 b = 1; #20 c = 1; #20 e = 1; #20 a = 0; #20 c = 0; #20 a = 1; #20 c = 1; #20 e = 0; #20 s = 0; #20 a = 0; #20 $finish(0);
  end
endmodule
