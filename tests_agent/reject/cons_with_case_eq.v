// 18.3: randomize() with의 제약에도 ===, !==를 쓸 수 없다
class C; rand int x; endclass
module t; C c = new; int y; initial $display("%0d", c.randomize() with { x !== y; }); endmodule
