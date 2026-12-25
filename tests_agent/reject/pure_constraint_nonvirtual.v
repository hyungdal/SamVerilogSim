// 18.5.2: pure constraint는 virtual class에만 둘 수 있다
class A; rand int x; pure constraint c; endclass
module t; A a; endmodule
