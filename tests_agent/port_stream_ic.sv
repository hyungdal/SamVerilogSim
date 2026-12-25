// args: -g2012 -gspecify -ginterconnect
// 포트 버퍼(-ginterconnect)가 있어도 스트리밍 연결은 스트리밍 순서로 이어져야 한다 (IEEE 1800-2017 11.4.14, 23.3.3)
module drv(output [7:0] q, output logic [7:0] v, input [7:0] d, output [7:0] e);
  reg [7:0] r;
  assign q = r;
  assign e = d;
  initial begin r = 8'h1e; v = 8'h1e; #10 r = 8'ha5; v = 8'hc3; end
endmodule
module top;
  wire [3:0] a, b, c, d, f, g, h, i;
  wire [7:0] e, o1, o2, o3;
  reg [3:0] x, y;
  drv u1(.q({<<{a, b}}), .v({<<4{c, d}}), .d({<<{x, y}}), .e(o1));
  drv u2(.q({<<2{e}}), .v({>>{f, g}}), .d({<<4{x, y}}), .e(o2));
  drv u3(.q({h, i}), .v(), .d({x, y}), .e(o3));
  initial begin
    x = 4'h1; y = 4'h7;
    #1 $display("%b %b | %b %b | %b | %b %b | %b %b", a, b, c, d, e, f, g, h, i);
    $display("%b %b %b", o1, o2, o3);
    #10 x = 4'hc; y = 4'h2;
    #1 $display("%b %b | %b %b | %b | %b %b | %b %b", a, b, c, d, e, f, g, h, i);
    $display("%b %b %b", o1, o2, o3);
  end
endmodule
