// 18.5.2: 가상이 아닌 클래스는 물려받은 pure constraint를 정의해야 한다
virtual class A; rand int x; pure constraint c; endclass
class B extends A; endclass
module t; B b; endmodule
