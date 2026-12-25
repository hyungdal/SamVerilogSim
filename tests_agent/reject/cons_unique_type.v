// 18.5.5: unique의 구성원은 정수형 변수나 그 배열이다
class C; rand int x; string s[2]; constraint c { unique {x, s}; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
