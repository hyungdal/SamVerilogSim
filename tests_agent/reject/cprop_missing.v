// 8.25: 매개변수 클래스의 특수화에 없는 속성(매개변수로 고른 기반 클래스에도 없다)
class B0; int x; endclass
class B1; int y; endclass
class C #(type B = B0) extends B; int a; endclass
module t; C #(B1) c = new; initial begin c.a = 1; c.y = 2; c.x = 3; end endmodule
