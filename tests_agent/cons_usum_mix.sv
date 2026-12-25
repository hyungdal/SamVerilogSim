// unique와 합, 다른 기능과의 조합: 손으로 쓴 덧셈, 같은 배열에 건 두 합, 원소의 순서·범위 제약, soft, dist와 solve-before,
// 다른 변수까지 든 unique(합은 배열만), 원소가 아닌 식의 합(item * 2), randomize() with, std::randomize(), 크기 제약이 있는 큐.
class Hand;   // a[0] + … + a[7]을 손으로 썼다
  rand bit [4:0] a[8];
  constraint u { unique {a}; }
  constraint s { int'(a[0]) + int'(a[5]) + int'(a[2]) + int'(a[3]) + int'(a[4]) + int'(a[1]) + int'(a[6]) + int'(a[7]) == 28 + 3; }
endclass
class Two;    // 합 둘: 같아야 하는 값과 넘지 말아야 하는 값
  rand bit [5:0] a[12]; int lim;
  constraint u { unique {a}; }
  constraint s1 { a.sum() with (int'(item)) >= 66 + 2; }
  constraint s2 { a.sum() with (longint'(item)) <= lim; }
endclass
class Ord;    // 순서와 범위가 걸린 원소
  rand bit [5:0] a[14];
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == 91 + 14 * 10 + 6; }
  constraint lo { foreach (a[i]) a[i] >= 10; }
  constraint up { foreach (a[i]) if (i > 0 && i < 5) a[i] > a[i - 1]; }
  constraint fx { a[9] == 12; }
endclass
class Soft;
  rand bit [3:0] a[6]; rand bit [3:0] x;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == 21; }          // 15 + 6
  constraint p { soft a[0] == 11; soft a[1] == 0; soft x == a[2]; }
  constraint d { a[3] dist {1 := 1, 9 := 0}; solve a[3] before a[4]; }
endclass
class Wide;   // unique에는 x도 들지만 합은 배열만 더한다
  rand bit [3:0] a[8]; rand bit [3:0] x;
  constraint u { unique {a, x}; }
  constraint s { a.sum() with (int'(item)) == 28 + 4; }
endclass
class Expr;   // 원소 그대로가 아닌 합
  rand bit [3:0] a[8];
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item) * 2) == 2 * (28 + 4); }
  constraint t { a.sum() with (item.index < 4 ? int'(item) : 0) == 6; }
endclass
class Q;
  rand bit [4:0] q[$];
  constraint n { q.size() inside {[5:9]}; }
  constraint u { unique {q}; }
  constraint s { q.sum() with (int'(item)) == 36; }          // 0+…+8
endclass
module top;
  function automatic bit distinct(int v[]);
    foreach (v[i]) foreach (v[j]) if (i < j && v[i] == v[j]) return 0;
    return 1;
  endfunction
  function automatic int total(int v[]); int t; t = 0; foreach (v[i]) t += v[i]; return t; endfunction
  initial begin
    Hand h; Two t; Ord o; Soft sf; Wide w; Expr e; Q q; int bad, v[], n9; bit [3:0] l[5]; int k;
    h = new; bad = 0;
    repeat (5) begin if (!h.randomize()) bad++; v = new[8]; foreach (h.a[i]) v[i] = h.a[i]; if (total(v) != 31 || !distinct(v)) bad++; end
    $display("hand-written sum %s", bad ? "FAIL" : "PASS");

    t = new; bad = 0; v = new[12];
    t.lim = 70; repeat (4) begin if (!t.randomize()) bad++; foreach (t.a[i]) v[i] = t.a[i]; if (total(v) < 68 || total(v) > 70 || !distinct(v)) bad++; end
    t.lim = 68; if (!t.randomize()) bad++; foreach (t.a[i]) v[i] = t.a[i]; if (total(v) != 68 || !distinct(v)) bad++;
    t.lim = 67; if (t.randomize()) bad++;
    t.lim = 5000; repeat (3) begin if (!t.randomize()) bad++; foreach (t.a[i]) v[i] = t.a[i]; if (total(v) < 68 || !distinct(v)) bad++; end
    $display("two sums %s", bad ? "FAIL" : "PASS");

    o = new; bad = 0; v = new[14];
    repeat (4) begin
      if (!o.randomize()) bad++; foreach (o.a[i]) begin v[i] = o.a[i]; if (v[i] < 10) bad++; end
      if (total(v) != 237 || !distinct(v) || o.a[9] != 12) bad++;
      for (int i = 1; i < 5; i++) if (o.a[i] <= o.a[i - 1]) bad++;
    end
    $display("order and range %s", bad ? "FAIL" : "PASS");

    sf = new; bad = 0; v = new[6];
    repeat (5) begin
      if (!sf.randomize()) bad++; foreach (sf.a[i]) v[i] = sf.a[i];
      if (total(v) != 21 || !distinct(v) || sf.a[3] != 1) bad++;
      if (sf.a[0] != 11 || sf.a[1] != 0 || sf.x != sf.a[2]) bad++;   // {0, 1, 2, 3, 4, 11}뿐이다: soft는 모두 지킬 수 있다
    end
    if (!sf.randomize() with { a[0] == 5; }) bad++; foreach (sf.a[i]) v[i] = sf.a[i];
    if (total(v) != 21 || !distinct(v) || sf.a[0] != 5 || sf.a[1] != 0 || sf.a[3] != 1) bad++;   // a[0]의 soft만 버려진다
    if (sf.randomize() with { a[0] == 12; }) bad++;                  // 12 + 0+1+2+3+4 = 22
    $display("soft, dist, with %s", bad ? "FAIL" : "PASS");

    w = new; bad = 0; v = new[9];
    repeat (6) begin if (!w.randomize()) bad++; foreach (w.a[i]) v[i] = w.a[i]; v[8] = 0; if (total(v) != 32) bad++; v[8] = w.x; if (!distinct(v)) bad++; end
    $display("unique wider than the sum %s", bad ? "FAIL" : "PASS");

    e = new; bad = 0; v = new[8];
    repeat (4) begin if (!e.randomize()) bad++; foreach (e.a[i]) v[i] = e.a[i]; if (total(v) != 32 || !distinct(v) || v[0] + v[1] + v[2] + v[3] != 6) bad++; end
    $display("sum of an expression %s", bad ? "FAIL" : "PASS");

    bad = 0; v = new[5];
    repeat (5) begin
      k = 10 + 2;
      if (!std::randomize(l) with { unique {l}; l.sum() with (int'(item)) == k; }) bad++;
      foreach (l[i]) v[i] = l[i]; if (total(v) != 12 || !distinct(v)) bad++;
    end
    k = 9; if (std::randomize(l) with { unique {l}; l.sum() with (int'(item)) == k; }) bad++;
    $display("std::randomize %s", bad ? "FAIL" : "PASS");

    q = new; bad = 0; n9 = 0;
    repeat (12) begin
      if (!q.randomize()) bad++; v = new[q.q.size()]; foreach (q.q[i]) v[i] = q.q[i];
      if (total(v) != 36 || !distinct(v) || v.size() < 5 || v.size() > 9) bad++; if (v.size() == 9) n9++;
    end
    $display("queue with a size constraint %s", bad ? "FAIL" : "PASS");
  end
endmodule
