// args: -gspecify
// 지연 신호 하나에 원본이 둘이다(31.9)
module t(input c, d, e); wire dc, dd; specify $setuphold(posedge c, d, 3, -1, , , , dc, dd); $setuphold(posedge c, e, 3, -1, , , , dc, dd); endspecify endmodule
