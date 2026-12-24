// 12.6: 패턴 변수 이름은 한 패턴 안에서 하나뿐이다
module t; typedef struct { int a, b; } u; u x; initial if (x matches '{.n, .n}) $display("%d", n); endmodule
