// 18.5: 제약 블록의 이름은 클래스 안에서 찾는다. 없는 이름은 오류다
class C; rand int x; constraint c { x < nosuch; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
