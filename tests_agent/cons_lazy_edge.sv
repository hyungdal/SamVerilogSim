// 확인을 미루는 값 고르기의 경계값: 해가 하나뿐인 사슬, 형의 가장 작은 값·큰 값에 붙은 범위, 한 비트만 남는 범위, 64비트와 그보다 넓은 원소, 원소가 아주 적은 배열.
class One #(int N = 400);     // 양 끝이 같은 값으로 막혀 모든 원소가 그 값이다
  rand int a[N]; int k;
  constraint c { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; a[0] == k; a[N-1] == k; }
  function int bad(); int n = 0; foreach (a[i]) if (a[i] != k) n++; return n; endfunction
endclass

class Fit #(int N = 400);     // 엄격히 올라가는데 자리가 꼭 맞다: a[i] == base + i
  rand int a[N]; int base;
  constraint c { foreach (a[i]) if (i > 0) a[i] > a[i-1]; a[0] == base; a[N-1] == base + N - 1; }
  function int bad(); int n = 0; foreach (a[i]) if (a[i] != base + i) n++; return n; endfunction
endclass

class Ends #(int N = 300);    // 범위가 int의 가장 작은 값이나 큰 값에 붙어 있다
  rand int a[N]; bit top;
  constraint c { foreach (a[i]) { if (i > 0) a[i] >= a[i-1]; if (top) a[i] >= 32'sh7fff_fff0; else a[i] <= -32'sh7fff_fff0; } }
  function int bad(); int n = 0;
    foreach (a[i]) begin if (i > 0 && a[i] < a[i-1]) n++; if (top ? a[i] < 32'sh7fff_fff0 : a[i] > -32'sh7fff_fff0) n++; end
    return n; endfunction
endclass

class Bit1 #(int N = 300);    // 값이 둘뿐인 범위: 한 번 1이 나오면 그 뒤는 모두 1이다
  rand bit [31:0] a[N];
  constraint c { foreach (a[i]) { a[i] inside {[32'hdead_0000 : 32'hdead_0001]}; if (i > 0) a[i] >= a[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i][31:1] != 31'h6f56_8000) n++; if (i > 0 && a[i] < a[i-1]) n++; end return n; endfunction
endclass

class W64 #(int N = 300);     // 부호 없는 64비트, 맨 위 비트를 넘나드는 범위
  rand bit [63:0] a[N];
  constraint c { foreach (a[i]) { a[i] >= 64'h7fff_ffff_ffff_ff00; a[i] <= 64'h8000_0000_0000_00ff; if (i > 0) a[i] >= a[i-1]; } }
  function int bad(); int n = 0;
    foreach (a[i]) begin if (a[i] < 64'h7fff_ffff_ffff_ff00 || a[i] > 64'h8000_0000_0000_00ff) n++; if (i > 0 && a[i] < a[i-1]) n++; end
    return n; endfunction
endclass

class W100 #(int N = 150);    // 64비트보다 넓은 원소
  rand bit [99:0] a[N];
  constraint c { foreach (a[i]) { a[i] >= 100'd1 << 70; a[i] < (100'd1 << 70) + 100'd5000; if (i > 0) a[i] >= a[i-1]; } }
  function int bad(); int n = 0;
    foreach (a[i]) begin if (a[i] < 100'd1 << 70 || a[i] >= (100'd1 << 70) + 100'd5000) n++; if (i > 0 && a[i] < a[i-1]) n++; end
    return n; endfunction
endclass

class Few;                    // 원소 0, 1, 2, 3개와 작은 묶음: 미루지 않는 길
  rand int a[];
  constraint c { foreach (a[i]) { a[i] > -5; a[i] < 5; if (i > 0) a[i] >= a[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] <= -5 || a[i] >= 5) n++; if (i > 0 && a[i] < a[i-1]) n++; end return n; endfunction
endclass

module top;
  initial begin
    One #(400) o; Fit #(400) f; Ends #(300) e; Bit1 #(300) b; W64 #(300) w; W100 #(150) x; Few s; int bad, both, lo, hi;
    o = new; bad = 0;
    foreach (o.a[i]) o.a[i] = 1;
    begin int ks[4] = '{0, -1, 32'sh7fff_ffff, -32'sh8000_0000}; foreach (ks[j]) begin o.k = ks[j]; if (!o.randomize()) bad++; bad += o.bad(); end end
    $display("one: bad=%0d", bad);

    f = new; bad = 0;
    begin int bs[3] = '{0, -200, 32'sh7fff_ffff - 399}; foreach (bs[j]) begin f.base = bs[j]; if (!f.randomize()) bad++; bad += f.bad(); end end
    $display("fit: bad=%0d", bad);

    e = new; bad = 0;
    repeat (2) begin e.top = 0; if (!e.randomize()) bad++; bad += e.bad(); e.top = 1; if (!e.randomize()) bad++; bad += e.bad(); end
    $display("ends: bad=%0d", bad);

    b = new; bad = 0; both = 0;
    repeat (4) begin if (!b.randomize()) bad++; bad += b.bad(); if (b.a[0] != b.a[299]) both++; end
    $display("bit1: bad=%0d", bad);

    w = new; bad = 0; lo = 0; hi = 0;
    repeat (4) begin if (!w.randomize()) bad++; bad += w.bad(); if (!w.a[0][63]) lo++; if (w.a[299][63]) hi++; end
    $display("w64: bad=%0d cross=%0d", bad, lo >= 1 && hi >= 1);

    x = new; bad = 0;
    repeat (3) begin if (!x.randomize()) bad++; bad += x.bad(); end
    $display("w100: bad=%0d", bad);

    s = new; bad = 0;
    for (int n = 0; n <= 6; n++) repeat (3) begin s.a = new[n]; if (!s.randomize()) bad++; bad += s.bad(); if (s.a.size() != n) bad++; end
    $display("few: bad=%0d", bad);
  end
endmodule
