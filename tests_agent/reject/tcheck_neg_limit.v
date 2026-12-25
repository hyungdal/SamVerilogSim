// args: -gspecify
// 음수 한계는 $setuphold, $recrem에만 쓴다(31.9)
module t(input c, d); specify $setup(d, posedge c, -1); endspecify endmodule
