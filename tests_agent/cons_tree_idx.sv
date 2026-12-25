// 난수 인덱스가 큰 배열을 가리킬 때: 인덱스 변수를 먼저 정해도 제약은 그대로 지켜야 하고, 될 수 있는 인덱스가 몇 개뿐이어도 찾아야 한다.
// randc나 solve-before로 순서가 정해진 인덱스, 꺼 둔 인덱스(상태), 인덱스 둘, 될 수 있는 인덱스가 없는 경우도 본다.
class Chain;  // 올라가는 사슬의 한 자리가 조건을 지킨다
  rand int unsigned a[400];
  rand int unsigned idx;
  constraint up { foreach (a[i]) { a[i] < 1000; if (i > 0) a[i] >= a[i-1]; } }
  constraint at { idx < 400; a[idx] > 10; }
  function bit ok(); foreach (a[i]) if (a[i] >= 1000 || (i > 0 && a[i] < a[i-1])) return 0; return idx < 400 && a[idx] > 10; endfunction
endclass

class Few;    // 상태 배열 w가 1인 자리만 될 수 있다(네 곳)
  bit w[300];
  rand bit [8:0] idx;
  rand byte unsigned a[300];
  constraint c { idx < 300; w[idx] == 1; a[idx] == 200; a.sum() with (int'(item)) == 260; }
  function bit ok(); int t; t = 0; foreach (a[i]) t += a[i]; return idx < 300 && w[idx] && a[idx] == 200 && t == 260; endfunction
endclass

class Two;    // 인덱스 둘이 서로 다른 자리를 가리킨다
  rand bit [7:0] i, j;
  rand bit [9:0] a[150];
  constraint c { i < 150; j < 150; a[i] == a[j] + 500; foreach (a[k]) if (k > 0) a[k] >= a[k-1]; }
  function bit ok(); foreach (a[k]) if (k > 0 && a[k] < a[k-1]) return 0; return i < 150 && j < 150 && a[i] == a[j] + 500 && j < i; endfunction
endclass

class Cyc;    // randc 인덱스: 여덟 번에 여덟 자리를 한 번씩
  randc bit [2:0] idx;
  rand byte unsigned a[8];
  rand byte unsigned pad[150];
  constraint c { a[idx] == 99; a.sum() with (int'(item)) == 99; pad.sum() with (int'(item)) == 300 + idx; }
  function bit ok(); int t, p; t = 0; p = 0; foreach (a[k]) t += a[k]; foreach (pad[k]) p += pad[k]; return a[idx] == 99 && t == 99 && p == 300 + idx; endfunction
endclass

class Ord;    // solve-before가 인덱스보다 값을 먼저 정하라고 한다: 순서가 바뀌어도 제약은 같다
  rand bit [7:0] idx;
  rand bit [7:0] v;
  rand bit [7:0] a[200];
  constraint c { idx < 200; a[idx] == v; v inside {[250:255]}; solve v before idx; foreach (a[k]) if (k != 77) a[k] < 100; }
  function bit ok(); foreach (a[k]) if (k != 77 && a[k] >= 100) return 0; return idx == 77 && a[77] == v && v >= 250; endfunction
endclass

module top;
  initial begin
    Chain c; Few f; Two t; Cyc y; Ord o; int bad; bit seen[int];
    c = new; bad = 0; repeat (3) if (!c.randomize() || !c.ok()) bad++;
    c.idx.rand_mode(0);
    c.idx = 0;   if (!c.randomize() || !c.ok() || c.idx != 0) bad++;
    c.idx = 399; if (!c.randomize() || !c.ok() || c.idx != 399) bad++;
    c.idx = 400; if (c.randomize()) bad++;                               // 범위 밖의 상태 인덱스
    c.idx.rand_mode(1); if (!c.randomize() || !c.ok()) bad++;
    $display("chain %s", bad ? "FAIL" : "PASS");

    f = new; bad = 0; f.w[3] = 1; f.w[128] = 1; f.w[129] = 1; f.w[299] = 1;
    repeat (24) begin if (!f.randomize() || !f.ok()) bad++; seen[f.idx] = 1; end
    if (seen.size() < 2) bad++;                                         // 네 곳 가운데 늘 한 곳만 나오면 안 된다
    foreach (f.w[k]) f.w[k] = 0;
    f.w[150] = 1; repeat (2) if (!f.randomize() || !f.ok() || f.idx != 150) bad++;
    f.w[150] = 0; if (f.randomize()) bad++;                             // 될 수 있는 자리가 없다
    if (f.idx != 150 || f.a[150] != 200) bad++;                         // 실패하면 그대로다
    $display("few places %s", bad ? "FAIL" : "PASS");

    t = new; bad = 0; repeat (3) if (!t.randomize() || !t.ok()) bad++;
    $display("two indices %s", bad ? "FAIL" : "PASS");

    y = new; bad = 0; seen.delete();
    repeat (8) begin if (!y.randomize() || !y.ok()) bad++; if (seen.exists(y.idx)) bad++; seen[y.idx] = 1; end
    $display("randc index %s", bad || seen.size() != 8 ? "FAIL" : "PASS");

    o = new; bad = 0; repeat (4) if (!o.randomize() || !o.ok()) bad++;
    $display("solve before %s", bad ? "FAIL" : "PASS");
  end
endmodule
