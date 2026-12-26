// 제약 안의 상태 식(IEEE 1800-2017 18.3: 함수 호출, 실수, 문자열, 배열 원소), guard(18.5.13), 4값 난수 변수,
// x가 든 식(18.3: 만족하지 않는 것으로 본다). 출력은 난수열과 무관하다.
typedef enum { A, B, C, D } e_t;
class Node;
  rand bit [7:0] v;
  Node next;
  rand logic [7:0] l4;
  rand e_t e;
  rand integer ig;
  logic [7:0] st = 8'bx;
  real r = 2.5;
  string name = "abc";
  int tab[5] = '{10, 20, 30, 40, 50};
  int q[$] = '{7, 8, 9};
  int idx = 2;
  function int twice(int a); return 2 * a; endfunction
  constraint c1 { if (next != null) v < next.v; }
  constraint c2 { next == null || next.v > 5; }
  constraint c3 { v > twice(3); r > 2.0 -> v != 100; name == "abc" -> v != 101; name.len() == 3; }
  constraint c4 { l4 == tab[idx] + 1; e inside {B, D}; ig == -5; }
  constraint c5 { v inside {q, 200, [210:211]} || v == tab[0]; }
endclass
class XC;
  rand bit [3:0] a;
  logic [3:0] u = 4'bx;
  bit guard = 0;
  constraint c { guard -> a == u; }
endclass
module t;
  Node n1 = new, n2 = new; XC xc = new; int fails = 0;
  task chk(string n, bit ok); if (!ok) begin fails++; $display("BAD %s", n); end endtask
  initial begin
    repeat (20) begin chk("r", n1.randomize()); chk("v", n1.v > 6 && n1.l4 == 31 && (n1.e == B || n1.e == D) && n1.ig == -5 && n1.v inside {7, 8, 9, 10, 200, 210, 211}); chk("2state", !$isunknown(n1.l4) && !$isunknown(n1.ig)); end
    n1.next = n2; n2.v = 9; repeat (5) begin chk("g1", n1.randomize()); chk("g1v", n1.v < 9 && n1.v > 6); end
    n2.v = 3; chk("g2", !n1.randomize());
    n1.next = null; n1.r = 1.0; n1.name = "abcd"; chk("s1", !n1.randomize()); n1.name = "xyz"; chk("s2", n1.randomize());
    n1.idx = 7; chk("oob", !n1.randomize() && n1.l4 == 31);   // 범위 밖을 읽는 제약은 2값 배열에서도 해가 아니다(세션 49. 전에는 0으로 읽어 l4 == 1이었다). 실패하면 값은 그대로다
    n1.idx = 4; chk("oob back", n1.randomize() && n1.l4 == 51);
    chk("x0", xc.randomize()); xc.guard = 1; chk("x1", !xc.randomize()); xc.u = 4'd6; chk("x2", xc.randomize() && xc.a == 6);
    $display("fails=%0d", fails);
  end
endmodule
