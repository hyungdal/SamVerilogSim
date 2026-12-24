// $sscanf의 자릿수 규칙과 실수, 시간 형식
`timescale 1ns/10ps
module top;
  reg [63:0] a; real r; integer code; reg [80*8:1] str;
  initial begin
    code = $sscanf("01_?xzXZ", "%b", a); $display("%0d %b", code, a);
    a = 5; code = $sscanf("_01", "%b", a); $display("%0d %0d", code, a);
    code = $sscanf("aA_bB?", "%h", a); $display("%0d %h", code, a);
    code = $sscanf("-12_34", "%d", a); $display("%0d %0d", code, $signed(a));
    code = $sscanf("?", "%d", a); $display("%0d %b", code, a);
    code = $sscanf("2.e-1x", "%f", r); $display("%0d %f", code, r);
    r = 7; code = $sscanf("2.ea", "%f", r); $display("%0d %f", code, r);
    code = $sscanf("12-5", "%f%f", r, r); $display("%0d %f", code, r);
    code = $sscanf("123.456", "%5f%d", r, a); $display("%0d %f %0d", code, r, a);
    $timeformat(-9, 3, "ns", 20); code = $sscanf("10.0625", "%t", r); $display("%0d %f", code, r);
    code = $sscanf(str, "%d", a); $display("%0d", code);
    code = $sscanf("q", "%m", str); $display("%0d %0s", code, str);
  end
endmodule
