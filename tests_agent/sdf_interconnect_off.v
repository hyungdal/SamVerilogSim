// args: -g2012 -gspecify
// -ginterconnect가 없으면 INTERCONNECT와 PORT는 경고하고 쓰지 않는다. IOPATH는 그대로 적용한다
`timescale 1ps/1ps
module gbuf(input a, output y); buf (y, a); specify (a => y) = 0; endspecify endmodule
module blk(input a, output y); wire w; gbuf u0(a, w), u1(w, y); endmodule
module t;
  reg A = 0; wire Y; blk b0(A, Y);
  always @(Y) if ($time >= 500) $display("Y %b %0t", Y, $time);
  initial begin $sdf_annotate("tests_agent/sdf_interconnect_off.sdf", t); #1000 A = 1; #100 A = 0; #200 $finish(0); end
endmodule
