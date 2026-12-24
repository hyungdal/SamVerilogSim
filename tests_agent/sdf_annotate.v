// args: -g2012 -gspecify
`timescale 1ns/1ps
module g(output o, input a, b); assign o = a ^ b; specify (a => o) = 7; (b => o) = 8; endspecify endmodule
module t;
  reg a = 0, b = 0; wire x, y; g u1(x, a, b), u2(y, a, b);
  initial begin
    $sdf_annotate("tests_agent/sdf_slash.sdf", t); $monitor("%0t %b %b", $realtime, x, y);
    #20 a = 1; #20 a = 0; #20 b = 1; #20 b = 0; #20 $finish(0);
  end
endmodule
