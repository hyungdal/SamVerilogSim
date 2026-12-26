// 잘려 도는 합의 분포: 해를 버리거나 한쪽으로 몰지 않는지. 결과가 열린 합(`sum() == y`)의 y는 256개 값에 고르게(창의 양 끝에 몰리지 않는다),
// 한계가 걸린 y(`y < 100`)도 그 안에서 고르게, 넘친 횟수는 평균 둘레에 여러 값이, 이웃한 두 원소만 열면 모든 조합이,
// 4비트 원소 1024개는 열여섯 값이 비슷한 수로 나오는지 본다. 넘친 횟수를 한 값으로만 고르거나 창의 끝으로 당기는 변이를 잡는다.
class Y; rand bit [7:0] a[64]; rand bit [7:0] y; constraint c { a.sum() == y; } endclass
class Lim; rand bit [7:0] a[128]; rand bit [7:0] y; constraint c { a.sum() == y; y < 100; } endclass
class Ov; rand bit [7:0] a[40]; constraint c { a.sum() == 8'd9; } endclass
class N4; rand bit [3:0] a[1024]; constraint c { a.sum() with (8'(item)) == 8'd77; } endclass
module top;
  initial begin
    Y y; Lim l; Ov o; N4 n; int h[4], g[4], cnt[16], t, bad, ov[int], ovy[int], pair[int];
    y = new; bad = 0;
    repeat (240) begin if (!y.randomize()) bad++; h[y.y >> 6]++; t = 0; foreach (y.a[i]) t += $signed(y.a[i]); if ((t - y.y) % 256 != 0) bad++; ovy[(t - y.y) / 256]++; end   // 원소를 부호 있는 값으로 본 합이 넘친 횟수
    foreach (h[i]) if (h[i] < 35 || h[i] > 90) bad++;
    $display("open result is even over its values %s", bad ? "FAIL" : "PASS");
    $display("its overflow count takes several values %s", ovy.num() >= 5 ? "PASS" : "FAIL");
    l = new; bad = 0;
    repeat (160) begin if (!l.randomize()) bad++; if (l.y >= 100) bad++; g[l.y / 25]++; end
    foreach (g[i]) if (g[i] < 20 || g[i] > 65) bad++;
    $display("limited result is even inside the limit %s", bad ? "FAIL" : "PASS");
    o = new; bad = 0;
    repeat (100) begin if (!o.randomize()) bad++; t = 0; foreach (o.a[i]) t += o.a[i]; if (t % 256 != 9) bad++; ov[t >> 8]++; end
    foreach (ov[i]) if (i < 10 || i > 30 || ov[i] > 50) bad++;
    $display("overflow count spreads around the mean %s", bad == 0 && ov.num() >= 6 ? "PASS" : "FAIL");
    bad = 0;
    for (int i = 2; i < 40; i++) o.a[i].rand_mode(0);
    repeat (300) begin if (!o.randomize()) bad++; pair[o.a[0] >> 4]++; t = 0; foreach (o.a[i]) t += o.a[i]; if (t % 256 != 9) bad++; end
    foreach (pair[i]) if (pair[i] > 45) bad++;
    $display("two open elements take every combination %s", bad == 0 && pair.num() == 16 ? "PASS" : "FAIL");
    n = new; bad = 0;
    repeat (4) begin if (!n.randomize()) bad++; foreach (n.a[i]) cnt[n.a[i]]++; end
    foreach (cnt[i]) if (cnt[i] < 150 || cnt[i] > 420) bad++;
    $display("sixteen values in similar numbers %s", bad ? "FAIL" : "PASS");
    if (bad) $display("%p", cnt);
  end
endmodule
