// 12.6.2: 패턴 변수는 else에서 보이지 않는다
module t; typedef struct { int a, b; } u; u x; initial if (x matches '{.n, .m}) $display("%d", n); else $display("%d", m); endmodule
