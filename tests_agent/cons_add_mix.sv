// 긴 덧셈 제약과 다른 기능의 조합: foreach 안의 창(연속한 네 원소의 합), 함의, soft, dist와 solve-before, unique,
// randomize() with, std::randomize(), 합으로 정해지는 배열 크기, 객체 멤버가 항인 경우.
class Win;  // 연속한 네 원소의 합이 모두 같다
  rand bit [4:0] a[20];
  constraint c { foreach (a[i]) if (i + 3 < 20) a[i] + a[i + 1] + a[i + 2] + a[i + 3] == 40; }
  function bit ok(); for (int i = 0; i + 3 < 20; i++) if (a[i] + a[i + 1] + a[i + 2] + a[i + 3] != 40) return 0; return 1; endfunction
endclass
class Imp;  // 함의
  rand bit big; rand byte unsigned a[6];
  constraint c { big -> a[0] + a[1] + a[2] + a[3] + a[4] + a[5] > 1400; !big -> a[0] + a[1] + a[2] + a[3] + a[4] + a[5] < 20; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i]; return big ? s > 1400 : s < 20; endfunction
endclass
class Soft; // soft로 건 합은 꼭 지킬 제약에 밀린다
  rand byte unsigned a[5]; bit hard_on;
  constraint s { soft a[0] + a[1] + a[2] + a[3] + a[4] == 50; }
  constraint h { hard_on -> a[0] + a[1] + a[2] + a[3] >= 400; }
  function int sum(); return a[0] + a[1] + a[2] + a[3] + a[4]; endfunction
endclass
class Dist; // 한 항을 dist로 먼저 고른다
  rand byte unsigned a[5];
  constraint d { a[0] dist {0 := 1, 250 := 1}; solve a[0] before a[1], a[2], a[3], a[4]; }
  constraint c { a[0] + a[1] + a[2] + a[3] + a[4] == 260; }
  function bit ok(); return a[0] + a[1] + a[2] + a[3] + a[4] == 260 && (a[0] == 0 || a[0] == 250); endfunction
endclass
class Uniq; // 서로 다른 여덟 값의 합이 가장 작은 합(0+1+…+7 = 28)보다 2 크다
  rand bit [3:0] a[8];
  constraint u { unique {a}; }
  constraint c { a[0] + a[1] + a[2] + a[3] + a[4] + a[5] + a[6] + a[7] == 30; }
  function bit ok(); int s; s = 0; foreach (a[i]) begin s += a[i]; foreach (a[j]) if (i != j && a[i] == a[j]) return 0; end return s == 30; endfunction
endclass
class Sz;   // 합이 크기를 정한다
  rand bit [1:0] q[$]; rand byte unsigned b[4];
  constraint c { q.size() == b[0] + b[1] + b[2] + b[3]; q.size() inside {[5:9]}; foreach (b[i]) b[i] > 0; }
  function bit ok(); return q.size() == b[0] + b[1] + b[2] + b[3] && q.size() >= 5 && q.size() <= 9 && b[0] && b[1] && b[2] && b[3]; endfunction
endclass
class In; rand byte unsigned v; endclass
class Obj;  // 객체 멤버가 항이다
  rand In o[5]; rand byte unsigned w;
  function new(); foreach (o[i]) o[i] = new; endfunction
  constraint c { o[0].v + o[1].v + o[2].v + o[3].v + o[4].v + w == 1500; }
  function bit ok(); return o[0].v + o[1].v + o[2].v + o[3].v + o[4].v + w == 1500; endfunction
endclass
module top;
  initial begin
    Win w; Imp m; Soft s; Dist d; Uniq u; Sz z; Obj o; int bad, n0, n1; int unsigned p, q, r, t;
    w = new; bad = 0; repeat (5) if (!w.randomize() || !w.ok()) bad++; $display("windows %s", bad ? "FAIL" : "PASS");
    m = new; bad = 0; n0 = 0; n1 = 0;
    repeat (30) begin if (!m.randomize() || !m.ok()) bad++; if (m.big) n1++; else n0++; end
    if (!m.randomize() with { big; } || !m.big || !m.ok()) bad++;
    if (!m.randomize() with { a[0] + a[1] + a[2] + a[3] + a[4] == 3; } || m.big || !m.ok()) bad++;
    $display("implication %s", bad || !n0 || !n1 ? "FAIL" : "PASS");
    s = new; bad = 0;
    s.hard_on = 0; repeat (5) if (!s.randomize() || s.sum() != 50) bad++;
    s.hard_on = 1; repeat (5) if (!s.randomize() || s.sum() - s.a[4] < 400) bad++;
    if (s.randomize() with { a[0] + a[1] + a[2] + a[3] + a[4] == 51; }) bad++;   // 꼭 지킬 제약 둘이 부딪힌다
    s.hard_on = 0; if (!s.randomize() with { a[0] + a[1] + a[2] + a[3] + a[4] == 51; } || s.sum() != 51) bad++;
    $display("soft %s", bad ? "FAIL" : "PASS");
    d = new; bad = 0; n0 = 0; n1 = 0;
    repeat (40) begin if (!d.randomize() || !d.ok()) bad++; if (d.a[0]) n1++; else n0++; end
    $display("dist and solve-before %s", bad || n0 < 5 || n1 < 5 ? "FAIL" : "PASS");
    u = new; bad = 0; repeat (5) if (!u.randomize() || !u.ok()) bad++; $display("unique %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (5) if (!std::randomize(p, q, r, t) with { p + q + r + t == 1000; p < 300; q < 300; r < 300; t < 300; } || p + q + r + t != 1000 || p >= 300 || q >= 300 || r >= 300 || t >= 300) bad++;
    if (std::randomize(p, q, r, t) with { p + q + r + t == 1197; p < 300; q < 300; r < 300; t < 300; }) bad++;
    $display("std::randomize %s", bad ? "FAIL" : "PASS");
    z = new; bad = 0; repeat (8) if (!z.randomize() || !z.ok()) bad++; $display("size from a sum %s", bad ? "FAIL" : "PASS");
    o = new; bad = 0; repeat (5) if (!o.randomize() || !o.ok()) bad++; $display("object members %s", bad ? "FAIL" : "PASS");
  end
endmodule
