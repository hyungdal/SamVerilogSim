// 잘려 도는 합에서 호출 사이에 상태가 바뀌는 경우. 호출마다 바뀌는 목표(상태 변수), constraint_mode로 켜고 끄는 범위(끄면 잘려 돌고 켜면 잘리지 않는다),
// rand_mode로 굳힌 원소, 바뀌는 배열 크기(31~33개와 700개), 번갈아 푸는 두 객체, 같은 시드의 재현성.
class A; rand bit [7:0] a[600]; bit [7:0] k; constraint c { a.sum() == k; } constraint lim { foreach (a[i]) a[i] < 2; } endclass
class S; rand bit [7:0] a[]; int n; constraint c { a.size() == n; a.sum() == 8'd131; } endclass
module top;
  function automatic int tot(bit [7:0] a[]); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
  initial begin
    A x, y; S s; int bad, t, big, same; bit [7:0] keep[600];
    x = new; x.lim.constraint_mode(0); bad = 0;
    for (int i = 0; i < 10; i++) begin x.k = 8'(i * 53 + 1); if (!x.randomize()) bad++; if (tot(x.a) % 256 != x.k) bad++; end
    $display("target moves between calls %s", bad ? "FAIL" : "PASS");
    bad = 0; x.k = 200;
    repeat (3) begin
      x.lim.constraint_mode(1); if (!x.randomize()) bad++; t = tot(x.a); if (t != 200) bad++; foreach (x.a[i]) if (x.a[i] > 1) bad++;
      x.lim.constraint_mode(0); if (!x.randomize()) bad++; t = tot(x.a); if (t % 256 != 200) bad++; big = 0; foreach (x.a[i]) if (x.a[i] > 1) big++; if (big < 400) bad++; end
    $display("range switched on and off %s", bad ? "FAIL" : "PASS");
    bad = 0; x.k = 17;
    for (int i = 0; i < 300; i++) x.a[i].rand_mode(0);
    foreach (x.a[i]) keep[i] = x.a[i];
    repeat (4) begin if (!x.randomize()) bad++; if (tot(x.a) % 256 != 17) bad++; for (int i = 0; i < 300; i++) if (x.a[i] != keep[i]) bad++; end
    for (int i = 0; i < 300; i++) x.a[i].rand_mode(1);
    same = 0; repeat (3) begin if (!x.randomize()) bad++; if (tot(x.a) % 256 != 17) bad++; for (int i = 0; i < 300; i++) if (x.a[i] == keep[i]) same++; end
    $display("frozen elements %s", bad == 0 && same < 100 ? "PASS" : "FAIL");
    s = new; bad = 0;
    for (int i = 0; i < 8; i++) begin
      s.n = i == 3 ? 700 : i == 6 ? 2 : 31 + i % 3; if (!s.randomize()) bad++; if (s.a.size() != s.n || tot(s.a) % 256 != 131) bad++; end
    $display("array size changes %s", bad ? "FAIL" : "PASS");
    y = new; y.lim.constraint_mode(0); bad = 0;
    for (int i = 0; i < 6; i++) begin
      x.k = 8'(i); y.k = 8'(255 - i); if (!x.randomize()) bad++; if (!y.randomize()) bad++;
      if (tot(x.a) % 256 != i || tot(y.a) % 256 != 255 - i) bad++; end
    $display("two objects in turn %s", bad ? "FAIL" : "PASS");
    bad = 0; x.k = 90;
    x.srandom(11); if (!x.randomize()) bad++; foreach (x.a[i]) keep[i] = x.a[i];
    void'(x.randomize());
    x.srandom(11); if (!x.randomize()) bad++; foreach (x.a[i]) if (keep[i] != x.a[i]) bad++;
    $display("same seed, same answer %s", bad ? "FAIL" : "PASS");
  end
endmodule
