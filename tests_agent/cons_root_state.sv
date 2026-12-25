// 뿌리가 굳지 않은 큰 합의 호출 사이 상태: 호출마다 바뀌는 한계(아래로, 위로, 평균을 지나), rand_mode(0)로 굳힌 원소(합이 그 값을 안고 간다),
// 한계가 난수였다가 rand_mode(0)로 상태가 되는 것, constraint_mode로 끄고 켜기, 바뀌는 배열 크기(32개 앞뒤), 번갈아 푸는 두 객체, 같은 시드의 재현성.
class T;
  rand bit [7:0] a[300]; rand int k; int lim;
  constraint c { a.sum() with (int'(item)) < k; }
  constraint l { k <= lim; k > 0; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class D;
  rand bit [5:0] d[]; int lim;
  constraint c { d.sum() with (int'(item)) > lim; }
  function int sum(); int s = 0; foreach (d[i]) s += d[i]; return s; endfunction
endclass
module top;
  initial begin
    T t, u; D d; int bad, s, lims[6] = '{50000, 500, 76000, 1, 38250, 7}, keep[300], sz[5] = '{31, 32, 33, 200, 16};
    t = new; bad = 0;
    foreach (lims[i]) begin t.lim = lims[i]; repeat (2) begin if (!t.randomize()) bad++; s = t.sum(); if (!(s < t.k) || t.k > t.lim || t.k <= 0) bad++; end end
    $display("moving limit %s", bad ? "FAIL" : "PASS");

    bad = 0; t.lim = 40000; void'(t.randomize());
    for (int i = 0; i < 300; i += 3) begin t.a[i] = 100; t.a[i].rand_mode(0); end   // 100개가 100으로 굳는다: 합은 10000 이상
    repeat (3) begin if (!t.randomize()) bad++; s = t.sum(); if (!(s < t.k)) bad++; for (int i = 0; i < 300; i += 3) if (t.a[i] != 100) bad++; end
    t.lim = 10001; if (!t.randomize() || t.sum() != 10000 || t.k != 10001) bad++;
    t.lim = 10000; if (t.randomize()) bad++;
    for (int i = 0; i < 300; i += 3) t.a[i].rand_mode(1);
    if (!t.randomize() || !(t.sum() < t.k) || t.k > 10000) bad++;
    $display("frozen elements %s", bad ? "FAIL" : "PASS");

    bad = 0; t.lim = 60000; t.k.rand_mode(0);
    t.k = 20000; repeat (2) begin if (!t.randomize() || !(t.sum() < 20000) || t.k != 20000) bad++; end
    t.k = 300; repeat (2) begin if (!t.randomize() || !(t.sum() < 300) || t.k != 300) bad++; end
    t.k = 70000; t.l.constraint_mode(0); repeat (2) begin if (!t.randomize() || !(t.sum() < 70000)) bad++; end
    t.l.constraint_mode(1); if (t.randomize()) bad++;   // k가 상태인데 lim을 넘는다
    t.k.rand_mode(1); if (!t.randomize() || !(t.sum() < t.k) || t.k > 60000) bad++;
    $display("limit turned into state %s", bad ? "FAIL" : "PASS");

    bad = 0; t.c.constraint_mode(0); if (!t.randomize()) bad++;
    t.c.constraint_mode(1); t.lim = 100; if (!t.randomize() || !(t.sum() < t.k) || t.k > 100) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");

    d = new; bad = 0;
    foreach (sz[i]) begin
      d.d = new[sz[i]]; d.lim = sz[i] * 63 - 5; repeat (2) if (!d.randomize() || !(d.sum() > d.lim) || d.d.size() != sz[i]) bad++;
      d.lim = sz[i] * 20; repeat (2) if (!d.randomize() || !(d.sum() > d.lim)) bad++;
    end
    $display("array size changes %s", bad ? "FAIL" : "PASS");

    u = new; bad = 0; t.lim = 30000; u.lim = 900;
    repeat (3) begin
      if (!t.randomize() || !(t.sum() < t.k) || t.k > 30000) bad++;
      if (!u.randomize() || !(u.sum() < u.k) || u.k > 900) bad++;
    end
    $display("two objects in turn %s", bad ? "FAIL" : "PASS");

    bad = 0; t.srandom(77); void'(t.randomize()); foreach (keep[i]) keep[i] = t.a[i]; s = t.k;
    void'(t.randomize());
    t.srandom(77); void'(t.randomize()); foreach (keep[i]) if (keep[i] != t.a[i]) bad++; if (s != t.k) bad++;
    $display("same seed, same answer %s", bad ? "FAIL" : "PASS");
  end
endmodule
