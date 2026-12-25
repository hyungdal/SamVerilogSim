// 18.11: randomize()의 인자는 그 객체의 속성 이름이어야 한다
class C; rand int x; endclass
module t; C c = new; int i; initial i = c.randomize(x + 1); endmodule
