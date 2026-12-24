// args: -g2005
// SV 전에는 reg를 output 포트에 연결할 수 없다
module m(output o); assign o = 1; endmodule
module t; reg r; m u(.o(r)); endmodule
