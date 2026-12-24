module top;
 reg [3:0] v; reg r;
 wire al = r; wire [3:0] al4 = v; wire [4:0] cc = {r, v}; wire [1:0] ps = v[2:1]; wire b0 = v[0]; wire [3:0] sum = v + 1; wire eq = v == 5; wire rx = ^v; wire ro = |v; wire lg = !v; wire lgr = !r; wire nn = ~r; wire aa = r & v[0]; wire la = r && v; wire mx = r ? v[0] : 1'b0; wire [3:0] sh = v << 1; wire [3:0] shv = v >> r; wire bs = v[r]; wire [7:0] ext = v; wire [3:0] neg = -v; wire [7:0] rep = {2{v}}; wire lt = v < 9; wire gt; buf(gt, r); wire signed [7:0] sx = $signed(v); wire [1:0] tr = v; wire ce = v === 5; wire [3:0] mul = v*3; wire [3:0] dv = v/2; wire [4:0] sum5 = v + r;
 task show; $display("al=%b al4=%b cc=%b ps=%b b0=%b sum=%b eq=%b rx=%b ro=%b lg=%b lgr=%b nn=%b aa=%b la=%b mx=%b sh=%b shv=%b bs=%b ext=%b neg=%b rep=%b lt=%b gt=%b sx=%b tr=%b ce=%b mul=%b dv=%b sum5=%b", al,al4,cc,ps,b0,sum,eq,rx,ro,lg,lgr,nn,aa,la,mx,sh,shv,bs,ext,neg,rep,lt,gt,sx,tr,ce,mul,dv,sum5); endtask
 initial begin #1 r = 0; v = 0; #1 show; r = 1; v = 5; show; #1 show; end
endmodule
