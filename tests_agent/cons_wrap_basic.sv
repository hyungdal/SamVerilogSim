// 폭에서 잘려 도는 큰 합의 기본 동작(세션 41): 범위의 합이 결과의 폭을 넘으면 덧셈 트리를 잘리지 않는 폭으로 만들고(`lateSums`의 WT)
// 아랫자리만 결과에 이어, 넘친 횟수(뿌리의 윗자리)를 먼저 고른 뒤 마디를 굳혀 내려간다(`rootFirst`의 `nwrap`).
// 바이트 1024개를 제 폭 8비트로 더한 합, 16비트로 자른 합, 4비트 원소를 8비트로 0 확장한 합, 부호 있는 바이트의 합에서
// 제약이 맞는지, 호출마다 값이 달라지는지, 원소가 양 끝 값으로 쏠리지 않는지 본다. 고치기 전에는 전의 방식이라 세 번 푸는 데 8~30초가 걸렸다.
class A; rand bit [7:0] a[1024]; constraint c { a.sum() == 8'd77; } endclass
class B; rand bit [15:0] a[1024]; constraint c { foreach (a[i]) a[i] < 1000; a.sum() with (16'(item)) == 777; } endclass
class C; rand bit [3:0] a[1024]; constraint c { a.sum() with (8'(item)) == 8'd77; } endclass
class D; rand byte a[300]; constraint c { a.sum() == 8'sd5; } endclass
module top;
  initial begin
    A x; B y; C z; D w; int bad, ends, diff, prev, t, seen[int];
    x = new; bad = 0; diff = 0; prev = -1; seen.delete();
    repeat (6) begin
      if (!x.randomize()) bad++; t = 0; ends = 0;
      foreach (x.a[i]) begin t += x.a[i]; if (x.a[i] == 0 || x.a[i] == 255) ends++; end
      if (t % 256 != 77) bad++; if (ends > 100) bad++; if (x.a[7] != prev) diff++; prev = x.a[7]; seen[t / 256] = 1; end
    $display("bytes in their own width %s", bad ? "FAIL" : "PASS");
    $display("values and the overflow count change %s", diff >= 4 && seen.num() >= 3 ? "PASS" : "FAIL");

    y = new; bad = 0; diff = 0; prev = -1;
    repeat (6) begin
      if (!y.randomize()) bad++; t = 0; ends = 0;
      foreach (y.a[i]) begin t += y.a[i]; if (y.a[i] >= 1000) bad++; if (y.a[i] == 0 || y.a[i] == 999) ends++; end
      if (t % 65536 != 777) bad++; if (t < 65536) bad++; if (ends > 100) bad++; if (y.a[7] != prev) diff++; prev = y.a[7]; end
    $display("sum cut to 16 bits %s", bad ? "FAIL" : "PASS");
    $display("values change %s", diff >= 4 ? "PASS" : "FAIL");

    z = new; bad = 0; seen.delete();
    repeat (6) begin
      if (!z.randomize()) bad++; t = 0; ends = 0;
      foreach (z.a[i]) begin t += z.a[i]; if (z.a[i] == 0 || z.a[i] == 15) ends++; seen[z.a[i]] = 1; end
      if (t % 256 != 77) bad++; if (ends > 400) bad++; end
    $display("zero-extended 4-bit elements %s", bad ? "FAIL" : "PASS");
    $display("all sixteen values appear %s", seen.num() == 16 ? "PASS" : "FAIL");

    w = new; bad = 0; seen.delete();
    repeat (6) begin
      if (!w.randomize()) bad++; t = 0; ends = 0;
      foreach (w.a[i]) begin t += w.a[i]; if (w.a[i] == -128 || w.a[i] == 127) ends++; if (w.a[i] < 0) seen[0] = 1; else seen[1] = 1; end
      if (((t % 256) + 256) % 256 != 5) bad++; if (ends > 40) bad++; end
    $display("signed bytes %s", bad ? "FAIL" : "PASS");
    $display("both signs appear %s", seen.num() == 2 ? "PASS" : "FAIL");
  end
endmodule
