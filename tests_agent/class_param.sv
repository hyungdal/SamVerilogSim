// 8.25: 특수화마다 static이 따로 있고, 같은 인자의 특수화는 같은 타입이다. 8.24 클래스 밖 정의, 8.7 타입 지정 생성자
class Cnt #(type T = int, int N = 2);
  static int made; T v[N];
  function new(); made++; endfunction
  extern function int bits();
  static function int get(); return made; endfunction
endclass
function int Cnt::bits(); return 8 * N; endfunction
class Stack #(type T = byte) extends Cnt #(T, 4);
  T q[$]; typedef Stack #(T) self;
  function self push(T x); q.push_back(x); return this; endfunction
  function T pop(); return q.pop_back(); endfunction
endclass
class A; virtual function string n(); return "A"; endfunction endclass
class B extends A; virtual function string n(); return "B"; endfunction endclass
module t;
  Cnt c0; Cnt #(int, 2) c1; Cnt #(.N(3)) c2; Stack #(shortint) s; Stack #(string) z; A a;
  initial begin
    c0 = new; c1 = new; c2 = new; c1 = c0;
    $display("%0d %0d %0d", Cnt#()::get(), Cnt#(int, 3)::made, Cnt#(byte)::made);
    $display("%0d %0d", c1.bits(), c2.bits());
    s = new; void'(s.push(1).push(2).push(-3)); $display("%0d %0d %0d", s.pop(), s.pop(), s.bits());
    z = new; void'(z.push("x")); void'(z.push("yz")); $display("%s%s", z.pop(), z.pop());
    a = B::new; $display("%s", a.n());
  end
endmodule
