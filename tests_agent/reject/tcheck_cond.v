// args: -gspecify
// 조건에서 신호를 합칠 수 없다(31.7)
module t(input c, d, a, b); specify $setup(d, posedge c &&& (a && b), 1); endspecify endmodule
