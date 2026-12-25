// 18.5.4: randc 변수에는 dist를 쓸 수 없다
class C; randc bit [3:0] y; constraint c { y dist {3 := 1, 10 := 5}; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
