// 18.5.14: randc 변수에는 soft 제약을 걸 수 없다
class C; randc bit [3:0] y; constraint c { soft y > 4; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
