// 8.18: local 생성자는 파생 클래스에서도 부를 수 없다
class A; local function new(); endfunction static function A mk(); A a = new; return a; endfunction endclass
class B extends A; endclass
module t; A a; B b; initial begin a = A::mk(); b = new; end endmodule
