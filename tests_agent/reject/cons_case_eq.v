// 18.3: 제약에는 4값 연산자 ===, !==를 쓸 수 없다
class C; rand int x; int y; constraint c { x === y; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
