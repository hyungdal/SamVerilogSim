// args: -gspecify
// 한계는 상수여야 한다
module t(input c, d); reg [3:0] l = 1; specify $setup(d, posedge c, l); endspecify endmodule
