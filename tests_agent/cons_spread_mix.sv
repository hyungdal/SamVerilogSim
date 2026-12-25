// 다른 기능과의 조합: 원소를 굳히는 길이 상태 제약이 아니라 rand_mode(0)일 때, `randomize() with`로 굳힐 때, 바이트 원소의 `sum() with (int'(item))`, 큐,
// 열린 두 원소 사이의 다른 제약(같지 않다, 순서), 범위가 서로 다른 열린 원소(넓은 하나와 좁은 여럿). 가능한 조합이 모두 나와야 한다.
class M;   // rand_mode로 굳힌다
  rand int a[40]; int t;
  constraint r { foreach (a[i]) a[i] inside {[5:9]}; }
  constraint c { a.sum() == t; }
  function int pairs(int p, int q, int s, int n);
    bit seen[int];
    foreach (a[i]) begin a[i] = 5 + i % 5; a[i].rand_mode(i == p || i == q); end
    t = s; foreach (a[i]) if (i != p && i != q) t += a[i];
    repeat (n) begin int x = 0; if (!randomize()) return -1; foreach (a[i]) x += a[i]; if (x != t) return -1; seen[a[p]] = 1; end
    return seen.size();
  endfunction
endclass
class B;   // 바이트와 큐, 열린 원소 사이의 제약
  rand bit [7:0] a[64]; rand byte unsigned q[$]; int t, tq; bit fixed[64]; bit ne, lt;
  constraint f { foreach (a[i]) if (fixed[i]) a[i] == 100; foreach (a[i]) a[i] inside {[98:102]}; }
  constraint c { a.sum() with (int'(item)) == t; }
  constraint n { if (ne) a[2] != a[61]; if (lt) a[2] < a[61]; }
  constraint z { q.size() == 50; foreach (q[i]) if (i != 4 && i != 45) q[i] == 3; foreach (q[i]) q[i] < 8; q.sum() with (int'(item)) == tq; }
endclass
class W;   // 넓은 원소 하나와 좁은 원소 열
  rand int a[48]; int t;
  constraint r { foreach (a[i]) if (i == 0) a[i] inside {[0:100]}; else if (i >= 30 && i < 40) a[i] inside {[0:10]}; else a[i] == 2; }
  constraint c { a.sum() == t; }
endclass
module top;
  initial begin
    M m = new; B b = new; W w = new; int bad = 0; bit sa[int], sq[int]; int x, big;
    if (m.pairs(0, 39, 14, 150) != 5) bad++;
    if (m.pairs(11, 28, 13, 150) != 4) bad++;
    $display("rand_mode %s", bad ? "FAIL" : "PASS");
    bad = 0;
    foreach (m.a[i]) m.a[i].rand_mode(1);
    m.t = 37 * 6 + 21;
    repeat (150) begin   // with로 서른일곱을 굳히고 셋을 남긴다
      if (!m.randomize() with { foreach (a[i]) if (i != 1 && i != 20 && i != 38) a[i] == 6; }) bad++;
      sa[m.a[1] * 100 + m.a[20]] = 1;
    end
    $display("randomize with %s", bad || sa.size() < 17 ? "FAIL" : "PASS");   // 19가지 가운데 드문 둘은 빠질 수 있다
    bad = 0; sa.delete();
    foreach (b.fixed[i]) b.fixed[i] = i != 2 && i != 61;
    b.t = 6400; b.tq = 48 * 3 + 7;
    repeat (150) begin
      if (!b.randomize()) bad++;
      x = 0; foreach (b.a[i]) x += b.a[i]; if (x != 6400) bad++;
      x = 0; foreach (b.q[i]) x += b.q[i]; if (x != b.tq) bad++;
      sa[b.a[2]] = 1; sq[b.q[4]] = 1;
    end
    $display("bytes %s", bad || sa.size() != 5 ? "FAIL" : "PASS");       // 98~102
    $display("queue %s", sq.size() != 8 ? "FAIL" : "PASS");               // 0~7
    bad = 0; sa.delete(); b.ne = 1;
    repeat (150) begin if (!b.randomize() || b.a[2] == b.a[61]) bad++; sa[b.a[2]] = 1; end
    $display("not equal %s", bad || sa.size() != 4 ? "FAIL" : "PASS");   // (100,100)이 빠진다
    bad = 0; sa.delete(); b.lt = 1;
    repeat (100) begin if (!b.randomize() || b.a[2] >= b.a[61]) bad++; sa[b.a[2]] = 1; end
    $display("ordered %s", bad || sa.size() != 2 ? "FAIL" : "PASS");     // (98,102) (99,101)
    bad = 0; sa.delete(); w.t = 37 * 2 + 60; big = 0;
    repeat (400) begin
      if (!w.randomize()) bad++;
      x = 0; foreach (w.a[i]) x += w.a[i]; if (x != w.t) bad++;
      if (w.a[0] > 60 || w.a[0] < 0) bad++;
      sa[w.a[0]] = 1; if (w.a[0] < 10) big++;
    end
    // 좁은 열의 합은 50 둘레라 넓은 원소는 0~30쯤에 퍼진다. 전에는 10~29에 몰려 10 아래가 거의 나오지 않았다
    $display("wide and narrow %s", bad || sa.size() < 20 || big < 60 ? "FAIL" : "PASS");
    bad = 0; sa.delete(); w.t = 37 * 2 + 2;
    repeat (200) begin if (!w.randomize()) bad++; sa[w.a[0]] = 1; end
    $display("wide near the low end %s", bad || sa.size() != 3 ? "FAIL" : "PASS");   // 0, 1, 2
  end
endmodule
