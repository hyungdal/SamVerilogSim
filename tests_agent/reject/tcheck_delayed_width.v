// args: -gspecify
// 지연 신호의 폭이 원본과 다르다(31.9)
module t(input c, input [3:0] d); wire dc; wire [1:0] dd; specify $setuphold(posedge c, d, 3, -1, , , , dc, dd); endspecify endmodule
