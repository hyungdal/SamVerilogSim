// args: -g2012
// 겹친 generate 반복은 genvar를 함께 쓸 수 없다
module t; genvar i; for (i = 0; i < 2; i = i + 1) for (i = 0; i < 2; i = i + 1) wire x; endmodule
