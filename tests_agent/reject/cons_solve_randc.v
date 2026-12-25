// 18.5.10: randc 변수는 solve ... before에 쓸 수 없다
class C; rand bit x; randc bit [3:0] y; constraint c { x -> y == 0; solve x before y; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
