// task 안 변수, 이름 있는 블록의 parameter, generate 안 defparam, 상위 모듈 이름, 암시적 net
module leaf(input a, output y); parameter P = 0; wire t = ~a; assign y = t; initial #1 $display("%m P=%0d", P); endmodule
module sub(input a, output y);
  leaf l1(a, w); leaf l2(w, y);
  defparam l1.P = 11;
  initial begin : blk parameter Q = 0; localparam R = Q + 1; #2 $display("%m R=%0d", R); end
  task tk; parameter K = 1; reg [7:0] v; begin v = K; #1 v = v + 1; end endtask
  initial #5 top.hits = top.hits + 1;
endmodule
module id(a, a); inout a; endmodule
module top;
  integer hits; reg r; wire w, y0, y1; genvar g;
  assign w = 1'b0;
  sub s0(r, y0); sub s1(r, y1);
  defparam s1.blk.Q = 7, s1.tk.K = 40;
  for (g = 0; g < 2; g = g + 1) begin : lp leaf q(r, o); defparam lp[g].q.P = g + 20; end
  function [w0-1:0] cp; input [w0-1:0] w0; cp = w0; endfunction
  localparam w0 = 8;
  wire p, n; reg en; assign p = en ? 1'b1 : 1'bz; id link(p, n);
  wire [3:0] bus; pullup (bus[0], bus[3]); pulldown (bus[1], bus[2]);
  integer fo, nd, c0, c1, cx;
  initial begin
    hits = 0; r = 0; en = 0;
    s1.tk; $display("v=%0d", s1.tk.v);
    #3 $display("%b%b %h", y0, y1, cp(8'ha5));
    en = 1; #1 $display("%b%b %b", p, n, bus);
    #5 $display("hits=%0d", hits);
    $write("%0d ", $countdrivers(w, fo, nd, c0, c1, cx)); $display("%0d %0d %0d %0d %0d", fo, nd, c0, c1, cx);
    force w = 1; $write("%0d ", $countdrivers(w, fo, nd, c0, c1, cx)); $display("%0d %0d %0d %0d %0d", fo, nd, c0, c1, cx);
  end
endmodule
