// 18.7: with (이름 목록)이 있으면 목록에 든 이름만 클래스에서 찾는다. x는 목록에 없고 호출한 곳에도 없다
class C; rand int x; endclass
module t; C c = new; int y; initial $display("%0d", c.randomize() with (y) { x < 3; }); endmodule
