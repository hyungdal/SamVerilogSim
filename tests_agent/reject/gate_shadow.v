// 게이트 인스턴스 이름은 바깥 범위의 이름을 가린다
int g = 1;
module t; wire a; buf g(a, 1); initial $display(g); endmodule
