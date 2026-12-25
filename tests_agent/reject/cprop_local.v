// 8.18: 매개변수 클래스의 local 속성은 밖에서 쓸 수 없다(배치를 먼저 해도 접근 검사는 그대로다)
class C #(int K = 1); int a; local int hid; int b; endclass
module t; C #(2) c = new; initial begin c.b = 1; c.hid = 2; end endmodule
