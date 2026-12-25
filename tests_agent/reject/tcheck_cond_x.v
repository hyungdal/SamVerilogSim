// args: -gspecify
// 조건은 1비트 0이나 1과 비교한다(31.7)
module t(input c, d, a); specify $setup(d, posedge c &&& (a === 1'bx), 1); endspecify endmodule
