// soft 제약과 disable soft (IEEE 1800-2017 18.5.14): 우선순위가 높은 것부터 지킬 수 있으면 지킨다
class A1; rand int b; constraint c1 { soft b > 4; soft b < 12; } endclass
class A2 extends A1; constraint c2 { soft b == 20; } constraint c3; endclass
constraint A2::c3 { soft b > 100; }
class D0; rand int b; constraint c1 { soft b > 4; soft b < 12; } constraint c2 { disable soft b; } constraint c3 { soft b == 20; } endclass
class D1; rand int b, c; constraint c1 { soft b == 3; soft c == 4; soft b + c == 7; } constraint c2 { disable soft b; } endclass   // b를 쓴 것만 버린다
class Inner; rand bit [7:0] v; constraint c { soft v == 9; } endclass
class Outer; rand Inner in = new; rand bit [7:0] w; constraint c { soft in.v == w; soft w == 3; } endclass   // 담는 객체의 soft가 담긴 객체의 것보다 높다
class G; rand bit m; rand bit [7:0] x; bit en = 1; rand bit [3:0] q[4];
  constraint c { m -> soft x == 5; !m -> soft x == 77; if (en) soft x < 100; else soft x > 200; }
  constraint f { foreach (q[i]) soft q[i] == i + 1; q[2] != 3; }
endclass
class S; rand int dy[]; constraint c { soft dy.size() == 3; dy.size() < 6; foreach (dy[i]) soft dy[i] == 10 * i; } endclass
class H; rand bit [3:0] x; constraint c { x > 10; soft x < 5; soft x[0] == 1; } endclass
module top;
  A1 a1 = new; A2 a2 = new; D0 d0 = new; D1 d1 = new; Outer o = new; G g = new; S s = new; H h = new;
  int fails = 0, ok, n;
  task check(string what, bit c); if (!c) begin fails++; $display("FAILED: %s", what); end endtask
  initial begin
    repeat (20) begin
      ok = a1.randomize(); check("a1", ok && a1.b > 4 && a1.b < 12);
      ok = a2.randomize(); check("a2: the last constraint of the derived class wins", ok && a2.b > 100);
      ok = a2.randomize() with { soft b == 90; }; check("with has the highest priority", ok && a2.b == 90);
      ok = a2.randomize() with { b < 50; }; check("hard beats soft, then c2", ok && a2.b == 20);
      ok = a2.randomize() with { b < 8; }; check("fall back to the base class", ok && a2.b > 4 && a2.b < 8);
      ok = a2.randomize() with { b < 0; }; check("no soft holds", ok && a2.b < 0);
      ok = d0.randomize(); check("disable soft, then a new soft", ok && d0.b == 20);
      ok = d0.randomize() with { disable soft b; soft b < 0; }; check("disable soft in with", ok && d0.b < 0);
      ok = d1.randomize(); check("disable soft keeps the constraints without b", ok && d1.c == 4);
      if (d1.b == 3) n++;
      ok = o.randomize(); check("outer over inner", ok && o.w == 3 && o.in.v == 3);
      ok = o.randomize() with { w == 8; }; check("outer over inner 2", ok && o.in.v == 8);
      ok = o.randomize() with { in.v != w; }; check("inner soft when the outer one fails", ok && o.w == 3 && o.in.v == 9);
      g.en = 1; ok = g.randomize(); check("soft under an implication", ok && g.x == (g.m ? 5 : 77));
      check("soft in foreach", g.q[0] == 1 && g.q[1] == 2 && g.q[2] != 3 && g.q[3] == 4);
      g.en = 0; ok = g.randomize(); check("soft in else", ok && g.x > 200);
      ok = s.randomize(); check("soft size", ok && s.dy.size() == 3 && s.dy[0] == 0 && s.dy[1] == 10 && s.dy[2] == 20);
      ok = s.randomize() with { dy.size() == 5; dy[1] == 7; }; check("soft size overridden", ok && s.dy.size() == 5 && s.dy[1] == 7 && s.dy[4] == 40);
      ok = h.randomize(); check("unsatisfiable soft is dropped, the next one is kept", ok && h.x > 10 && h.x[0]);
    end
    check("the disabled soft has no effect", n < 20);
    g.constraint_mode(0); ok = g.randomize();   // 꺼 둔 제약의 soft는 없다
    $display("fails=%0d", fails);
  end
endmodule
