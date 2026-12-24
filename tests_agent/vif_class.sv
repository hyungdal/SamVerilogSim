// 25.9: virtual interface를 클래스와 task에서 쓰기
interface bus #(int W = 8) (input logic clk); logic [W-1:0] d; logic v = 0; modport drv(output d, v, input clk); task put(int x); @(posedge clk); d = W'(x); v = 1; @(negedge clk); v = 0; endtask endinterface
class Drv; virtual bus b; int sent; function new(virtual bus b); this.b = b; endfunction
  task run(int n); repeat (n) begin @(posedge b.clk); b.d <= b.d + 1; b.v <= 1; sent++; end @(posedge b.clk) b.v <= 0; endtask endclass
module t;
  logic clk = 0; always #5 clk = ~clk; bus b0(clk), b1(clk); virtual bus vb; Drv d0, d1; int got;
  always @(posedge clk) if (b1.v) got += b1.d;
  initial begin
    if (vb == null) $display("null"); b0.d = 0; b1.d = 10; d0 = new(b0); d1 = new(b1); vb = b1;
    fork d0.run(2); d1.run(3); join
    $display("%0d %0d %0d %0d", b0.d, vb.d, d1.sent, vb == b1); vb = b0; vb.put(300); $display("%0d %0d", b0.d, b0.v);
    #20 $display("%0d", got); $finish;
  end
endmodule
