// args: -g2012 -gspecify
// DIVIDER, COND, CONDELSE, INCREMENT, 와일드카드 INSTANCE. Icarus 12가 지원하지 않는 것
`timescale 1ns/1ps
module g(output o, input a, b); assign o = a ^ b; specify if (b) (a => o) = 7; if (!b) (a => o) = 6; ifnone (a => o) = 5; (b => o) = 8; endspecify endmodule
module mid(output o, input a, b); g u2(o, a, b); endmodule
module t;
  reg a = 0, b = 0; wire x, y; g u1(x, a, b); mid m(y, a, b);
  initial begin
    $sdf_annotate("tests_agent/sdf_dot.sdf", t); $monitor("%0t %b %b", $realtime, x, y);
    #20 a = 1; #20 a = 0; #20 b = 1; #20 a = 1; #20 b = 0; #20 $finish(0);
  end
endmodule
