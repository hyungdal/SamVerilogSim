// args: -g2012
// 0번 복제는 연결 안에서만 (11.4.12.1)
module t; reg [7:0] r; initial r = {0{1'b1}}; endmodule
