// 18.5.8.1: foreach는 배열을 돈다
class C; rand int x; real r; constraint c { foreach (r[i]) x == 0; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
