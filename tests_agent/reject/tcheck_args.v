// args: -gspecify
// 인수가 모자란다(31.3)
module t(input c, d); specify $setup(d, posedge c); endspecify endmodule
