// 잘려 도는 합의 실패와 거부. 홀짝이 안 맞는 목표(원소가 모두 짝수), 4의 배수뿐인 원소와 목표 2, 넘쳐도 닿지 않는 목표(참인 합의 구간 200~300에 없는 나머지),
// `randomize() with`로 더한 모순, x인 목표. 실패하면 값이 그대로 남고, 풀 수 있게 바꾸면 다시 풀린다.
class Ev; rand bit [7:0] a[200]; bit [7:0] k; constraint c { foreach (a[i]) a[i][0] == 0; a.sum() == k; } endclass
class M4; rand bit [7:0] a[200]; bit [7:0] k; constraint c { foreach (a[i]) a[i] % 4 == 0; a.sum() == k; } endclass
class Gap; rand bit [3:0] a[100]; bit [7:0] k; constraint c { foreach (a[i]) a[i] inside {[2:3]}; a.sum() with (8'(item)) == k; } endclass
class X; rand bit [7:0] a[100]; logic [7:0] k; constraint c { a.sum() == k; } endclass
module top;
  function automatic int tot(bit [7:0] a[]); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
  initial begin
    Ev e; M4 m; Gap g; X x; int bad, t; bit [7:0] keep[200];
    e = new; bad = 0;
    e.k = 6; if (!e.randomize()) bad++; if (tot(e.a) % 256 != 6) bad++; foreach (e.a[i]) keep[i] = e.a[i];
    e.k = 7; if (e.randomize()) bad++; foreach (e.a[i]) if (e.a[i] != keep[i]) bad++;
    e.k = 8; if (!e.randomize()) bad++; if (tot(e.a) % 256 != 8) bad++; foreach (e.a[i]) if (e.a[i][0]) bad++;
    $display("odd target with even elements %s", bad ? "FAIL" : "PASS");
    m = new; bad = 0;
    m.k = 2; if (m.randomize()) bad++;
    m.k = 252; if (!m.randomize()) bad++; if (tot(m.a) % 256 != 252) bad++; foreach (m.a[i]) if (m.a[i] % 4) bad++;
    $display("target off the grid of the elements %s", bad ? "FAIL" : "PASS");
    g = new; bad = 0;
    g.k = 100; if (g.randomize()) bad++;
    g.k = 45; if (g.randomize()) bad++;
    g.k = 199; if (g.randomize()) bad++;
    g.k = 44; if (!g.randomize()) bad++; t = 0; foreach (g.a[i]) t += g.a[i]; if (t != 300) bad++;
    g.k = 200; if (!g.randomize()) bad++; t = 0; foreach (g.a[i]) t += g.a[i]; if (t != 200) bad++;
    g.k = 255; if (!g.randomize()) bad++; t = 0; foreach (g.a[i]) t += g.a[i]; if (t != 255) bad++;
    g.k = 0; if (!g.randomize()) bad++; t = 0; foreach (g.a[i]) t += g.a[i]; if (t != 256) bad++;
    $display("target out of reach even after overflow %s", bad ? "FAIL" : "PASS");
    bad = 0; e.k = 10;
    if (e.randomize() with { a.sum() == 8'd12; }) bad++;
    if (!e.randomize() with { a.sum() == 8'd10; a[3] == 8'd40; }) bad++; if (tot(e.a) % 256 != 10 || e.a[3] != 40) bad++;
    $display("contradiction from randomize() with %s", bad ? "FAIL" : "PASS");
    x = new; bad = 0;
    x.k = 8'bx; if (x.randomize()) bad++;
    x.k = 8'd1; if (!x.randomize()) bad++; if (tot(x.a) % 256 != 1) bad++;
    $display("x target %s", bad ? "FAIL" : "PASS");
  end
endmodule
