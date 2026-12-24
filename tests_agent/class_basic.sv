// 8장: 상속, 가상 메서드, interface class, static, 얕은 복사, null 객체의 비가상 메서드 호출
interface class Shape;
  pure virtual function int area();
  pure virtual function string name();
endclass
virtual class Base implements Shape;
  pure virtual function int area();
  static int made = 0;
  protected int id;
  function new(); id = ++made; endfunction
  virtual function string name(); return "base"; endfunction
  function int getId(); return id; endfunction
  function string plain(); return "plain"; endfunction
endclass
class Sq extends Base;
  int w = 3;
  function new(int w0 = 0); super.new(); if (w0) w = w0; endfunction
  virtual function int area(); return w * w; endfunction
  virtual function string name(); return {"sq:", super.name()}; endfunction
endclass
class Rect extends Sq;
  int h;
  function new(int a, int b); super.new(a); h = b; endfunction
  virtual function int area(); return w * h; endfunction
endclass
class Node; int v; Node next; int q[$]; endclass
class Late; int a = 7; int b = a + 1; function new(); b += 10; endfunction endclass
module t;
  Shape s[$]; Base b; Sq q; Rect r; Node n, m; Late l; int k;
  initial begin
    q = new; r = new(4, 5); s.push_back(q); s.push_back(r); b = r;
    foreach (s[i]) $display("%0d %s", s[i].area(), s[i].name());
    $display("id %0d %0d made %0d", q.getId(), b.getId(), Base::made);
    k = $cast(q, b); $display("cast %0d %0d", k, q.area());
    q = new; k = $cast(r, q); $display("cast %0d", k);
    n = new; n.v = 1; n.next = new; n.next.v = 2; n.q = '{1, 2};
    m = new n; m.v = 10; m.next.v = 20; m.q.push_back(3);
    $display("copy %0d %0d %0d %0d", n.v, n.next.v, n.q.size(), m.q.size());
    l = new; $display("late %0d %0d", l.a, l.b);
    q = null; $display("null %s", q.plain());
  end
endmodule
