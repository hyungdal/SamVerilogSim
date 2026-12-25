// args: -gspecify
// notifier는 1비트여야 한다(31.6)
module t(input c, d); reg [1:0] n; specify $setup(d, posedge c, 1, n); endspecify endmodule
