// 6.21, 26.3: 이름은 선언된 뒤에만 보인다. 그 앞에서는 바깥 범위의 이름이 보인다
package p; localparam int k = 5; typedef byte ty; endpackage
int g = 1; localparam int w = 3;
module t;
  int a = g;
  int g = 20;
  int b = g;
  localparam int c = w;
  localparam int w = 30;
  localparam int d = w;
  if (1) begin : gen
    localparam int e = w;
    localparam int w = 300;
    initial #1 $display("%0d %0d", e, w);
  end
  initial begin
    $display("%0d %0d %0d %0d", a, b, c, d);
    begin : blk
      int x; x = g;
      begin int g; g = 7; x += g; end
      $display("%0d", x);
    end
    begin import p::*; $display("%0d %0d", k, $bits(ty)); end
  end
endmodule
