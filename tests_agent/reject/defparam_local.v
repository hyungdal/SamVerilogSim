// args: -g2012
// parameter 포트 목록이 있으면 본문의 parameter는 localparam (6.20.1)
module m #(parameter A = 1); parameter B = 2; endmodule
module t; defparam u.B = 3; m u(); endmodule
