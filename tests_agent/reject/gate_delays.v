// args: -g2012
// buf의 지연은 두 개까지
module t; wire o; reg i; buf #(1,2,3) (o, i); endmodule
