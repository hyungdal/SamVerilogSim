// args: -g2005 -gspecify
module t(output [1:0] o, input [2:0] i); assign o = i[1:0]; specify (i => o) = 1; endspecify endmodule
