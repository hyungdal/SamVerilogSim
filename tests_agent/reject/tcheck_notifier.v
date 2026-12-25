// args: -gspecify
// notifier는 변수여야 한다(31.6)
module t(input c, d); wire n; specify $setup(d, posedge c, 1, n); endspecify endmodule
