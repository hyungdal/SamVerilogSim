// 18.5.5: randc 변수는 unique에 쓸 수 없다
class C; rand bit [3:0] x; randc bit [3:0] y; constraint c { unique {x, y}; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
