// 18.12: std::randomize()의 인자는 변수여야 한다
module t; wire [3:0] w; int i; initial i = std::randomize(w); endmodule
