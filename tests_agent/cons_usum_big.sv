// 큰 배열의 unique와 합: 8비트 48개(가장 작은 합 + 300), 6비트 64개(0~63의 순열), 7비트 70개의 가장 작은 합과 가장 큰 합 - 20,
// 풀 수 없는 합(가장 작은 합 - 1: 바로 실패해야 한다). 지금 5초쯤 걸리고, 고치기 전 빌드는 첫 줄에서 시간 안에 끝나지 않는다.
class U #(int N = 4, int W = 4);
  rand bit [W-1:0] a[N]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
endclass
module top;
  initial begin
    U #(48, 8) b; U #(64, 6) p; U #(70, 7) c; int bad;
    b = new; bad = 0;
    b.k = 1128 + 300; if (!b.randomize() || !b.ok()) bad++;
    b.k = 1127; if (b.randomize()) bad++;
    $display("48 x 8 bits %s", bad ? "FAIL" : "PASS");
    p = new; bad = 0;
    p.k = 2016; if (!p.randomize() || !p.ok()) bad++;
    p.k = 2017; if (p.randomize()) bad++;
    $display("64 x 6 bits %s", bad ? "FAIL" : "PASS");
    c = new; bad = 0;
    c.k = 2415; if (!c.randomize() || !c.ok()) bad++; foreach (c.a[i]) if (c.a[i] > 69) bad++;
    c.k = 127 * 70 - 2415 - 20; if (!c.randomize() || !c.ok()) bad++; foreach (c.a[i]) if (c.a[i] < 38) bad++;
    c.k = 2414; if (c.randomize()) bad++;
    c.k = 127 * 70 - 2414; if (c.randomize()) bad++;
    $display("70 x 7 bits %s", bad ? "FAIL" : "PASS");
  end
endmodule
