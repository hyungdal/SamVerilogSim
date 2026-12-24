// 8.21: 구현하지 않은 pure virtual
virtual class A; pure virtual function void f(); endclass
class B extends A; endclass
module t; B b; endmodule
