// args: -g2012 -gspecify -Ttyp
// SDF의 TIMINGCHECK가 한계를 바꾸는지 본다(IEEE 1800-2017 32.4). 원래 한계로는 위반이 나지 않는다
`timescale 1ps/1ps
module single(input c, d, r);
  specify $setup(d, posedge c, 1); $hold(posedge c, d, 1); $recovery(r, posedge c, 1); $removal(r, posedge c, 1); $width(posedge c, 1); $period(posedge c, 1); endspecify
endmodule
module pair(input c, d, r);
  specify $setuphold(posedge c, d, 1, 1); $recrem(r, posedge c, 1, 1); endspecify
endmodule
module sel(input c, en, q, input [4:0] d, input [0:1] e);
  specify
    $setup(posedge d[0], posedge c, 1); $setup(negedge d[0], posedge c, 1);
    $setup(d[1], posedge c, 1); $setup(d[1], negedge c, 1);
    $setup(d[2] &&& (en === 1'b1), posedge c, 1); $setup(d[2] &&& (en === 1'b0), posedge c, 1); $setup(d[2], posedge c, 1);
    $setup(d[3], posedge c &&& ~en, 1); $setup(d[3], posedge c &&& en, 1);
    $setuphold(posedge c, d[4], 1, 1,, en, q); $setuphold(posedge c, d[4], 1, 1,, q, en);
    $setup(e[0], posedge c, 1); $setup(e[1], posedge c, 1);
  endspecify
endmodule
module skews(input a, b);
  specify $skew(posedge a, posedge b, 1000); $timeskew(posedge a, posedge b, 1000); $fullskew(posedge a, posedge b, 1000, 1000); $nochange(posedge a, b, 0, 0); endspecify
endmodule
module t;
  reg c = 0, d = 0, r = 0, en = 1, a = 0, b = 0; reg [4:0] v = 0; reg [0:1] e = 0;
  single u1(c, d, r); single u2(c, d, r); single u0(c, d, r); pair u3(c, d, r); pair u4(c, d, r); sel s(c, en, 1'b1, v, e); skews k(a, b);
  initial begin
    $sdf_annotate("tests_agent/sdf_tcheck.sdf", t);
    $display("-- setup 15, recovery 12"); #85 d = 1; #3 r = 1; #12 c = 1; #30 c = 0; #100;
    $display("-- setup 25, hold 8, removal 6, width 11, period 80"); #75 d = 0; #25 c = 1; #6 r = 0; #2 d = 1; #3 c = 0; #69 c = 1; #30 c = 0; #100;
    $display("-- select: rise 15"); v = 5'h1f; e = 2'b11; #15 c = 1; #40 c = 0; #100;
    $display("-- select: fall 45, en 0"); en = 0; v = 0; e = 0; #45 c = 1; #40 c = 0; #100;
    $display("-- skew 45"); a = 1; #45 b = 1; #100 a = 0; b = 0; #100;
    $display("-- skew 45, data first"); b = 1; #45 a = 1; #10 b = 0; #100 a = 0; #100;
    $display("-- nochange"); b = 1; #4 a = 1; #50 b = 0; #2 a = 0; #100 $finish(0);
  end
endmodule
