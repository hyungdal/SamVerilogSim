// args: -g2012
// ~ 와 | 를 띄어 쓴 식은 단항 연산자 둘이라 문법에 없다
module t; wire [1:0] a; wire b = ~ |a; endmodule
