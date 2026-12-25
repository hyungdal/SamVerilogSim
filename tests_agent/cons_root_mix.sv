// 뿌리가 굳지 않은 큰 합과 다른 기능의 조합: 합이 다른 난수 변수와 같은 제약(그 변수에 범위, dist, 다른 식이 걸린 것), 난수 한계와 견주는 합,
// 원소의 범위 제약과 함께, 같은 배열에 걸린 두 합(앞 절반과 전체), 큐와 `randomize() with`, 조건 아래의 합(난수 조건), soft 한계.
class M;
  rand bit [7:0] a[512]; rand int y, k; rand bit en; int sel;
  constraint c {
    sel == 0 -> { a.sum() with (int'(item)) == y; y inside {[20000:30000]}; }
    sel == 1 -> { a.sum() with (int'(item)) == y; y dist {1000 := 1, 60000 := 1, 120000 := 1}; }
    sel == 2 -> { a.sum() with (int'(item)) == y + 7; y % 1000 == 0; y > 0; }
    sel == 3 -> { a.sum() with (int'(item)) < k; k inside {[3000:4000]}; }
    sel == 4 -> { en -> a.sum() with (int'(item)) < 2000; }
  }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class R;
  rand int a[160]; rand int half;
  constraint r { foreach (a[i]) a[i] inside {[10:90]}; }
  constraint c { a.sum() with (item.index < 80 ? item : 0) == half; a.sum() > 2 * half + 800; }
endclass
class Q;
  rand byte unsigned q[$];
  constraint z { q.size() == 400; }
  constraint c { q.sum() with (int'(item)) > 1000; }
  constraint s { soft q.sum() with (int'(item)) < 3000; }
endclass
module top;
  initial begin
    M m; R r; Q q; int bad, s, seen[int], on, h, t;
    m = new; bad = 0;
    m.sel = 0; repeat (4) begin if (!m.randomize()) bad++; s = m.sum(); if (s != m.y || s < 20000 || s > 30000) bad++; end
    $display("equal to a ranged variable %s", bad ? "FAIL" : "PASS");
    bad = 0; m.sel = 1;
    repeat (24) begin if (!m.randomize()) bad++; s = m.sum(); if (s != m.y) bad++; seen[s]++; end
    if (seen.size() != 3 || !seen.exists(1000) || !seen.exists(60000) || !seen.exists(120000)) bad++;   // dist의 세 값이 다 나온다(하나가 빠질 확률은 0.01% 아래)
    $display("equal to a dist variable %s", bad ? "FAIL" : "PASS");
    bad = 0; m.sel = 2; repeat (4) begin if (!m.randomize()) bad++; s = m.sum(); if (s != m.y + 7 || m.y % 1000 != 0 || m.y <= 0) bad++; end
    $display("equal to an expression %s", bad ? "FAIL" : "PASS");
    bad = 0; m.sel = 3; repeat (4) begin if (!m.randomize()) bad++; s = m.sum(); if (!(s < m.k) || m.k < 3000 || m.k > 4000) bad++; end
    $display("below a random limit %s", bad ? "FAIL" : "PASS");
    bad = 0; m.sel = 4; on = 0;
    repeat (6) begin if (!m.randomize()) bad++; s = m.sum(); if (m.en && !(s < 2000)) bad++; on += m.en; end
    repeat (3) begin if (!m.randomize() with { en == 1; }) bad++; if (!(m.sum() < 2000) || !m.en) bad++; end
    $display("under a random condition %s", bad ? "FAIL" : "PASS");

    r = new; bad = 0;
    repeat (3) begin
      if (!r.randomize()) bad++;
      h = 0; t = 0; foreach (r.a[i]) begin t += r.a[i]; if (i < 80) h += r.a[i]; if (r.a[i] < 10 || r.a[i] > 90) bad++; end
      if (h != r.half || !(t > 2 * h + 800)) bad++;
    end
    $display("two sums over one array %s", bad ? "FAIL" : "PASS");

    q = new; bad = 0;
    repeat (3) begin if (!q.randomize()) bad++; s = 0; foreach (q.q[i]) s += q.q[i]; if (!(s > 1000 && s < 3000) || q.q.size() != 400) bad++; end
    $display("queue with a soft limit %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (2) begin if (!q.randomize() with { q.sum() with (int'(item)) > 50000; }) bad++; s = 0; foreach (q.q[i]) s += q.q[i]; if (!(s > 50000)) bad++; end   // soft가 버려진다
    if (!q.randomize() with { q[0] == 200; q[399] == 7; q.sum() with (int'(item)) < 1100; }) bad++;
    s = 0; foreach (q.q[i]) s += q.q[i]; if (!(s > 1000 && s < 1100) || q.q[0] != 200 || q.q[399] != 7) bad++;
    $display("randomize with %s", bad ? "FAIL" : "PASS");
  end
endmodule
