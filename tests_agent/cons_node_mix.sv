// 마디를 먼저 굳히는 풀이와 다른 기능의 조합. 원소끼리 다른 제약으로 이어져 있으면 가지를 굳혀도 묶음이 갈라지지 않는다:
// 모두 이어진 사슬(바로 그만둔다), 양 끝만 이어진 경우(아래에서는 갈라진다), 다른 변수와 같은 원소, 원소가 아닌 식의 합,
// 가운데가 빈 값 집합(구간은 되는데 실제로는 안 되는 값), 같은 배열의 두 합, soft, dist와 solve-before, 함의 안의 합, 2차원 배열의 행 합, 난수 인덱스.
class Chain;
  rand bit [7:0] a[200]; int t;
  constraint o { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (i > 0 && a[i] < a[i-1]) bad++; end return bad + (s != t); endfunction
endclass
class Ends;
  rand int unsigned a[]; rand bit [15:0] k; int t;
  constraint z { a.size() == 500; foreach (a[i]) a[i] < 1000; k inside {[100:200]}; a[7] == k; a[499] > a[0]; }
  constraint c { a.sum() with (item * 2) == t; }
  function int check(); longint s = 0; int bad = 0; foreach (a[i]) begin s += a[i] * 2; if (a[i] >= 1000) bad++; end
    return bad + (s != t) + (a[7] != k) + (k < 100 || k > 200) + (a[499] <= a[0]) + (a.size() != 500); endfunction
endclass
class Gap;
  rand bit [7:0] a[64]; int t;
  constraint r { foreach (a[i]) a[i] inside {1, 5, [40:60], 200}; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (!(a[i] inside {1, 5, [40:60], 200})) bad++; end return bad + (s != t); endfunction
endclass
class Two;   // 전체의 합과, 짝수 자리만 더한 합
  rand bit [7:0] a[128]; int t, e;
  constraint c { a.sum() with (int'(item)) == t; a.sum() with (item.index % 2 == 0 ? int'(item) : 0) == e; }
  function int check(); int s = 0, x = 0; foreach (a[i]) begin s += a[i]; if (i % 2 == 0) x += a[i]; end return (s != t) + (x != e); endfunction
endclass
class Soft;
  rand bit [7:0] a[100]; rand bit [3:0] m; int t;
  constraint c { a.sum() with (int'(item)) == t; }
  constraint s { soft a[3] == 77; soft a[4] == 255; soft a[5] == 9; }
  constraint d { m dist {2 := 1, 9 := 1}; a[50] == m; solve m before a; }
endclass
class Imp;
  rand bit [7:0] a[80]; rand bit on; int t;
  constraint c { on -> a.sum() with (int'(item)) == t; }
endclass
class Rows;
  rand bit [7:0] g[3][48]; int t[3];
  constraint c { foreach (g[r]) g[r].sum() with (int'(item)) == t[r]; }
endclass
class Idx;
  rand bit [7:0] a[96]; rand bit [6:0] ix; int t;
  constraint c { a.sum() with (int'(item)) == t; ix < 96; a[ix] == 201; }
endclass
module top;
  initial begin
    Chain ch; Ends en; Gap gp; Two tw; Soft so; Imp im; Rows rw; Idx id; int bad, s, n2, n9;
    ch = new; bad = 0;
    for (int i = 0; i < 3; i++) begin ch.t = 3000 + i * 9000; if (!ch.randomize() || ch.check()) bad++; end
    $display("chain %s", bad ? "FAIL" : "PASS");

    en = new; bad = 0;
    for (int i = 0; i < 4; i++) begin en.t = 2000 + i * 300000; if (!en.randomize() || en.check()) bad++; end
    $display("linked ends %s", bad ? "FAIL" : "PASS");

    gp = new; bad = 0;
    gp.t = 64; if (!gp.randomize() || gp.check()) bad++;
    gp.t = 12800; if (!gp.randomize() || gp.check()) bad++;
    for (int i = 2; i < 6; i++) begin gp.t = 700 + i * 2000; if (!gp.randomize() || gp.check()) bad++; end
    gp.t = 65; if (gp.randomize()) bad++;   // 구간 [64, 12800] 안이지만 만들 수 없는 합
    $display("value sets %s", bad ? "FAIL" : "PASS");

    tw = new; bad = 0;
    tw.t = 12000; tw.e = 4000; if (!tw.randomize() || tw.check()) bad++;
    tw.t = 16320; tw.e = 16320; if (!tw.randomize() || tw.check()) bad++;   // 짝수 자리가 모두 255, 홀수 자리는 0
    tw.t = 500; tw.e = 0; if (!tw.randomize() || tw.check()) bad++;
    tw.t = 100; tw.e = 100; if (!tw.randomize() || tw.check()) bad++;       // 홀수 자리는 모두 0
    $display("two sums %s", bad ? "FAIL" : "PASS");

    so = new; bad = 0; n2 = 0; n9 = 0;
    repeat (6) begin
      so.t = 9000; if (!so.randomize()) bad++;
      s = 0; foreach (so.a[i]) s += so.a[i];
      if (s != 9000 || so.a[3] != 77 || so.a[4] != 255 || so.a[5] != 9 || so.a[50] != so.m) bad++;
      if (so.m == 2) n2++; else if (so.m == 9) n9++; else bad++;
    end
    so.t = 300; if (!so.randomize()) bad++;   // soft를 다 지킬 수 없다: 뒤의 것부터 지킨다
    s = 0; foreach (so.a[i]) s += so.a[i];
    if (s != 300 || so.a[5] != 9 || so.a[4] != 255 || so.a[3] == 77) bad++;
    $display("soft, dist %s", bad || n2 + n9 != 6 ? "FAIL" : "PASS");

    im = new; bad = 0; n2 = 0;
    repeat (8) begin
      im.t = 5000; if (!im.randomize()) bad++;
      s = 0; foreach (im.a[i]) s += im.a[i];
      if (im.on) begin n2++; if (s != 5000) bad++; end
    end
    im.t = 99999; if (!im.randomize() || im.on) bad++;   // 합을 만들 수 없으면 on이 0이어야 한다
    if (!im.randomize() with { on; t == 99999 -> a[0] == 1; }) ; else bad++;
    $display("implication %s", bad ? "FAIL" : "PASS");

    rw = new; bad = 0;
    rw.t = '{0, 12240, 5000};
    repeat (2) begin
      if (!rw.randomize()) bad++;
      foreach (rw.g[r]) begin s = 0; foreach (rw.g[r][c]) s += rw.g[r][c]; if (s != rw.t[r]) bad++; end
    end
    $display("row sums %s", bad ? "FAIL" : "PASS");

    id = new; bad = 0;
    repeat (3) begin
      id.t = 6000; if (!id.randomize()) bad++;
      s = 0; foreach (id.a[i]) s += id.a[i];
      if (s != 6000 || id.ix >= 96 || id.a[id.ix] != 201) bad++;
    end
    id.t = 200; if (id.randomize()) bad++;   // 201인 원소가 있어야 하는데 합이 200이다
    $display("random index %s", bad ? "FAIL" : "PASS");
  end
endmodule
