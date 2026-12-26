// 잘려 도는 합의 경계. 목표가 0·가장 큰 값·맨 윗자리 하나인 합, 항 31·32·33개, 범위의 합이 폭에 꼭 맞을 때(잘리지 않는다)와 한 칸 넘을 때,
// 한 번 넘쳐야만 닿는 목표(참인 합이 하나뿐이다), 1비트·2비트 폭, 넓은 트리가 64비트에 꼭 드는 합(56비트 100개)과 넘는 합(60비트 40개, 64비트 40개: 전의 방식).
class T #(int N = 32, int K = 0); rand bit [7:0] a[N]; constraint c { a.sum() == 8'(K); } endclass
class Fit #(int N = 42); rand bit [3:0] a[N]; constraint c { foreach (a[i]) a[i] <= 3; a.sum() with (8'(item)) == 8'd100; } endclass
class Once; rand bit [3:0] a[100]; constraint c { foreach (a[i]) a[i] inside {[2:3]}; a.sum() with (8'(item)) == 8'd1; } endclass
class P1; rand bit a[64]; constraint c { a.sum() == 1'b1; } endclass
class P2; rand bit [1:0] a[200]; constraint c { a.sum() == 2'd3; } endclass
class W56; rand bit [55:0] a[100]; constraint c { a.sum() == 56'd9; } endclass
class W60; rand bit [59:0] a[40]; constraint c { a.sum() == 60'd9; } endclass
class W64; rand longint a[40]; constraint c { a.sum() == 64'd9; } endclass
module top;
  function automatic bit chk(bit [7:0] a[], int k);
    bit [7:0] s = 0; foreach (a[i]) s += a[i]; return s == 8'(k);
  endfunction
  initial begin
    T #(1024, 0) z; T #(1024, 255) f; T #(1024, 128) h; T #(31, 200) t31; T #(32, 200) t32; T #(33, 200) t33;
    Fit #(42) f42; Fit #(43) f43; Once o; P1 p1; P2 p2; W56 w56; W60 w60; W64 w64;
    int bad, t; bit [55:0] s56; bit [59:0] s60; longint s64;
    z = new; f = new; h = new; bad = 0;
    repeat (3) begin
      if (!z.randomize() || !chk(z.a, 0)) bad++; if (!f.randomize() || !chk(f.a, 255)) bad++; if (!h.randomize() || !chk(h.a, 128)) bad++; end
    $display("targets 0, 255 and 128 %s", bad ? "FAIL" : "PASS");
    t31 = new; t32 = new; t33 = new; bad = 0;
    repeat (5) begin
      if (!t31.randomize() || !chk(t31.a, 200)) bad++; if (!t32.randomize() || !chk(t32.a, 200)) bad++; if (!t33.randomize() || !chk(t33.a, 200)) bad++; end
    $display("31, 32 and 33 terms %s", bad ? "FAIL" : "PASS");
    f42 = new; f43 = new; bad = 0;
    repeat (5) begin
      if (!f42.randomize()) bad++; t = 0; foreach (f42.a[i]) begin t += f42.a[i]; if (f42.a[i] > 3) bad++; end if (t != 100) bad++;
      if (!f43.randomize()) bad++; t = 0; foreach (f43.a[i]) begin t += f43.a[i]; if (f43.a[i] > 3) bad++; end if (t != 100) bad++; end
    $display("range sum just inside and just past the width %s", bad ? "FAIL" : "PASS");
    o = new; bad = 0;
    repeat (5) begin if (!o.randomize()) bad++; t = 0; foreach (o.a[i]) begin t += o.a[i]; if (o.a[i] < 2 || o.a[i] > 3) bad++; end if (t != 257) bad++; end
    $display("target reached only by one overflow %s", bad ? "FAIL" : "PASS");
    p1 = new; p2 = new; bad = 0;
    repeat (5) begin
      if (!p1.randomize()) bad++; t = 0; foreach (p1.a[i]) t += p1.a[i]; if (t % 2 != 1) bad++;
      if (!p2.randomize()) bad++; t = 0; foreach (p2.a[i]) t += p2.a[i]; if (t % 4 != 3) bad++; end
    $display("1-bit and 2-bit widths %s", bad ? "FAIL" : "PASS");
    w56 = new; w60 = new; w64 = new; bad = 0;
    repeat (3) begin
      if (!w56.randomize()) bad++; s56 = 0; foreach (w56.a[i]) s56 += w56.a[i]; if (s56 != 9) bad++;
      if (!w60.randomize()) bad++; s60 = 0; foreach (w60.a[i]) s60 += w60.a[i]; if (s60 != 9) bad++;
      if (!w64.randomize()) bad++; s64 = 0; foreach (w64.a[i]) s64 += w64.a[i]; if (s64 != 9) bad++; end
    $display("wide tree at and past 64 bits %s", bad ? "FAIL" : "PASS");
  end
endmodule
