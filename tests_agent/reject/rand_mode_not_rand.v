// 18.8: rand나 randc로 선언하지 않은 변수에는 rand_mode()를 쓸 수 없다
class C; rand int x; int y; endclass
module t; C c = new; initial c.y.rand_mode(0); endmodule
