// args: -g2012
// specparam을 parameter에 쓸 수 없다 (6.20.5)
module t; specparam s = 1; parameter p = s; endmodule
