// 18.5.8.1: 반복 변수가 배열의 차원보다 많다
class C; rand int a[3]; constraint c { foreach (a[i, j, k]) a[i][j] == 0; } endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
