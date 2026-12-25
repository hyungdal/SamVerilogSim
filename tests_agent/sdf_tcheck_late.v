// args: -g2012 -gspecify
// 값이 전달되는 중에 SDF로 지연을 바꾼다: 가던 값은 새 도착 시각으로 옮겨진다. 단위 변환의 반올림과 잘못된 항목도 본다
`timescale 1ps/1ps
module ff(input c, input [3:0] d); wire dc; wire [3:0] dd; specify $setuphold(posedge c, d, 1, 1,,,, dc, dd); endspecify endmodule
module bad(input c, d, e);
  specify $setup(d, posedge c, 1); $hold(posedge c, d, 1); $width(posedge c, 2); $period(posedge c, 5); $setuphold(posedge c, d, 1, 1); endspecify
endmodule
module loop(input c, d, e); wire dc, dd, de;
  specify $setuphold(posedge c, d, 1, 1,,,, dc, dd); $setuphold(posedge c, e, 1, 1,,,, dc, de); $setuphold(posedge d, e, 1, 1,,,, dd, de); endspecify
endmodule
`timescale 1ns/10ps
module prec(input c, a, output y); wire dc, da; assign y = a; specify (a => y) = 0.01; $setup(a, posedge c, 0.01); $setuphold(posedge c, a, 0, 0,,,, dc, da); endspecify endmodule
`timescale 1ps/1ps
module t;
  reg c = 0, a = 0, x = 0; reg [3:0] d = 0; wire y;
  ff u(c, d); prec p(c, a, y); bad b(c, x, x); loop l(x, c, a);
  always @(u.dd) $display("%0t dd=%0d", $time, u.dd); always @(u.dc) $display("%0t dc=%b", $time, u.dc); always @(y) $display("%0t y=%b", $time, y); always @(p.dc) $display("%0t p.dc=%b", $time, p.dc);
  initial begin
    $sdf_annotate("tests_agent/sdf_tcheck_late0.sdf", t); $sdf_annotate("tests_agent/sdf_tcheck_bad.sdf", t);
    #100 d = 1; #10 d = 2; #10 d = 3; #5 $display("-- 125: 31 -> 11"); $sdf_annotate("tests_agent/sdf_tcheck_late1.sdf", t); #1 d = 4;
    #74 d = 5; #4 d = 6; #2 $display("-- 206: 11 -> 31"); $sdf_annotate("tests_agent/sdf_tcheck_late0.sdf", t); #1 d = 7;
    #93 d = 8; #3 d = 9; $display("-- 303: 31 -> 0"); $sdf_annotate("tests_agent/sdf_tcheck_late2.sdf", t); d = 10; #1 d = 11;
    #96 a = 1; #30 c = 1; #100 $finish(0);
  end
endmodule
