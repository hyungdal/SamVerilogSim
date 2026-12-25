// args: -gspecify
// 지연 신호는 net이어야 한다(31.9)
module t(input c, d); reg dc; wire dd; specify $setuphold(posedge c, d, 3, -1, , , , dc, dd); endspecify endmodule
