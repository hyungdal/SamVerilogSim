// 18.7.1: local::은 randomize() with의 제약 블록에서만 쓸 수 있다
class C; rand int x; constraint c { x == local::x; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
