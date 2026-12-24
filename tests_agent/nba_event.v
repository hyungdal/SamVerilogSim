// a <= [repeat(n)] @(이벤트) b: 문장이 실행될 때부터 기다리고, 값은 그때의 b
module t;
  reg [3:0] x, y; reg [7:0] z; integer n; event e1, e2; reg clk = 0; reg [3:0] d = 5;
  always #5 clk = ~clk;
  initial begin
    {x, y} <= @(e1 or e2) 8'ha5; -> e2; #1 $display("%h %h", x, y);
    z = 0; z[5:2] <= @(e1, e2) d; d = 9; -> e1; #1 $display("%b", z);
    z = 8'hxx; z[8:-1] <= @e1 10'b1010101010; -> e1; #1 $display("%b", z);
    n = 2; x <= repeat (n) @(posedge clk) d; d = 3; @(x) $display("%0t %0d", $time, x);
    n = 0; y <= repeat (n) @(posedge clk) d; #1 $display("%0t %0d", $time, y);
    $finish(0);
  end
endmodule
