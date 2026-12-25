// 엄격한 사슬의 자리 세기와 다른 기능의 조합: 엄격한 것과 아닌 것이 섞인 사슬, 엇갈린 두 배열, 격자 꼴(한 원소에 앞선 것이 둘), 부호가 다른 견주기와 폭이 다른 견주기(자리를 세지 않는 길),
// 난수 조건에 따라 방향이 바뀌는 사슬, soft와 randomize() with, 사슬에 걸린 !=.
class Alt #(int N = 400);     // 짝수 자리는 엄격하게, 홀수 자리는 같아도 된다: 값이 N/2개면 꼭 맞는다
  rand int a[N]; int hi;
  constraint c { foreach (a[i]) { a[i] >= 0; a[i] <= hi; if (i > 0) { if (i % 2 == 0) a[i] > a[i-1]; else a[i] >= a[i-1]; } } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < 0 || a[i] > hi) n++; if (i > 0 && (i % 2 == 0 ? a[i] <= a[i-1] : a[i] < a[i-1])) n++; end return n; endfunction
endclass

class Zip #(int N = 200);     // a[0] < b[0] < a[1] < b[1] < ...
  rand int a[N], b[N]; int hi;
  constraint c { foreach (a[i]) { a[i] >= 0; b[i] <= hi; a[i] < b[i]; if (i > 0) b[i-1] < a[i]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < 0 || b[i] > hi || a[i] >= b[i]) n++; if (i > 0 && b[i-1] >= a[i]) n++; end return n; endfunction
endclass

class Grid #(int R = 20);     // 오른쪽과 아래로 엄격히 커진다: 가장 긴 길은 2R - 1칸
  rand int m[R][R]; int hi;
  constraint c { foreach (m[i, j]) { m[i][j] >= 0; m[i][j] <= hi; if (i > 0) m[i][j] > m[i-1][j]; if (j > 0) m[i][j] > m[i][j-1]; } }
  function int bad(); int n = 0; foreach (m[i, j]) begin if (m[i][j] < 0 || m[i][j] > hi) n++; if (i > 0 && m[i][j] <= m[i-1][j]) n++; if (j > 0 && m[i][j] <= m[i][j-1]) n++; end return n; endfunction
endclass

class Signs #(int N = 300);   // int를 부호 없는 한계와 견준다(부호 없는 견주기), shortint 사슬을 int 한계와 견준다(늘린 값)
  rand int a[N]; rand shortint s[N]; bit [31:0] u; int lim;
  constraint c { foreach (a[i]) { a[i] < u; s[i] < lim; s[i] >= lim - N; if (i > 0) { a[i] > a[i-1]; s[i] > s[i-1]; } } }
  function int bad(); int n = 0; foreach (a[i]) begin if ($unsigned(a[i]) >= u) n++; if (s[i] != lim - N + i) n++; if (i > 0 && a[i] <= a[i-1]) n++; end return n; endfunction
endclass

class Flip #(int N = 60);     // 방향이 난수 조건에 달렸다(견주기가 정해지지 않아 자리를 세지 않는다)
  rand int a[N]; rand bit en;
  constraint c { foreach (a[i]) { a[i] inside {[0:N]}; if (i > 0) { en -> a[i] > a[i-1]; !en -> a[i] < a[i-1]; } } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < 0 || a[i] > N) n++; if (i > 0 && (en ? a[i] <= a[i-1] : a[i] >= a[i-1])) n++; end return n; endfunction
endclass

class Soft #(int N = 300);    // soft로 준 값은 자리가 있을 때만 지켜진다
  rand int a[N];
  constraint c { foreach (a[i]) { a[i] inside {[0:2*N]}; if (i > 0) a[i] > a[i-1]; } soft a[N/2] == 5; soft a[N-1] == 2 * N - 3; }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < 0 || a[i] > 2 * N) n++; if (i > 0 && a[i] <= a[i-1]) n++; end return n; endfunction
endclass

class Odd #(int N = 300);     // 이웃과 1 차이는 안 된다: 값이 2N - 1개면 a[i] == 2i뿐이다(자리 세기로는 드러나지 않는 막다른 값)
  rand int a[N];
  constraint c { foreach (a[i]) { a[i] inside {[0:2*N-2]}; if (i > 0) { a[i] > a[i-1]; a[i] != a[i-1] + 1; } } }
  function int bad(); int n = 0; foreach (a[i]) if (a[i] != 2 * i) n++; return n; endfunction
endclass

module top;
  initial begin
    Alt #(400) al; Zip #(200) z; Grid #(20) g; Signs #(300) s; Flip #(60) fl; Soft #(300) so; Odd #(300) od; int bad, ups, kept;
    al = new; bad = 0;
    begin int hs[3] = '{199, 200, 100000}; foreach (hs[j]) begin al.hi = hs[j]; repeat (3) begin if (!al.randomize()) bad++; bad += al.bad(); end end end
    $display("alt: bad=%0d", bad);
    z = new; bad = 0;
    begin int hs[3] = '{399, 401, 1 << 30}; foreach (hs[j]) begin z.hi = hs[j]; repeat (3) begin if (!z.randomize()) bad++; bad += z.bad(); end end end
    $display("zip: bad=%0d", bad);
    g = new; bad = 0;
    begin int hs[3] = '{38, 45, 5000}; foreach (hs[j]) begin g.hi = hs[j]; repeat (3) begin if (!g.randomize()) bad++; bad += g.bad(); end end end
    $display("grid: bad=%0d", bad);
    s = new; bad = 0;
    begin s.u = 32'd100000; s.lim = 32767; repeat (3) begin if (!s.randomize()) bad++; bad += s.bad(); end
      s.u = 32'd300; s.lim = -32768 + 300; repeat (3) begin if (!s.randomize()) bad++; bad += s.bad(); end end
    $display("signs: bad=%0d", bad);
    fl = new; bad = 0; ups = 0;
    repeat (12) begin if (!fl.randomize()) bad++; bad += fl.bad(); ups += fl.en; end
    $display("flip: bad=%0d both=%0d", bad, ups > 0 && ups < 12);
    so = new; bad = 0; kept = 0;
    repeat (4) begin if (!so.randomize()) bad++; bad += so.bad(); if (so.a[299] == 597) kept++; if (so.a[150] == 5) bad++; end
    repeat (3) begin if (!so.randomize() with { a[10] == 10; a[20] == 21; }) bad++; bad += so.bad(); if (so.a[10] != 10 || so.a[20] != 21) bad++; end
    $display("soft: bad=%0d kept=%0d", bad, kept);
    od = new; bad = 0;
    repeat (2) begin if (!od.randomize()) bad++; bad += od.bad(); end
    $display("odd: bad=%0d", bad);
  end
endmodule
