// 빈 곳이 있는 값 집합의 큰 합에서 답이 한쪽으로 쏠리지 않는지(값을 집합 안에서 고르되 해를 버리지 않는다). 기대값은 넉넉한 범위로만 본다.
// 0 아니면 1000인 원소 64개의 합 32000: 원소마다 1000이 되는 비율이 반쯤이다. 두 덩어리(0~10, 1000~1010)의 합: 덩어리 안의 값이 끝 값만 나오지 않는다.
// 조각이 넷인 집합: 조각마다 나온다. 원소 둘만 열린 합: 가능한 조합이 모두 나온다.
class T;
  rand int a[64]; int t;
  constraint r { foreach (a[i]) a[i] inside {0, 1000}; }
  constraint c { a.sum() == t; }
endclass
class K;
  rand int a[64]; int t;
  constraint r { foreach (a[i]) a[i] inside {[0:10], [1000:1010]}; }
  constraint c { a.sum() == t; }
endclass
class F;
  rand bit [7:0] a[128]; int t;
  constraint r { foreach (a[i]) a[i] inside {1, 5, [40:60], 200}; }
  constraint c { a.sum() with (int'(item)) == t; }
endclass
class D;   // 48개 가운데 둘만 열려 있다
  rand int a[48]; int t;
  constraint r { foreach (a[i]) a[i] inside {2, 4, [10:12], 20}; }
  constraint c { a.sum() == t; }
endclass
module top;
  initial begin
    T t; K k; F f; D d; int cnt[64], lo, hi, bad;
    t = new; t.t = 32000; bad = 0;
    for (int n = 0; n < 60; n++) begin if (!t.randomize()) bad++; foreach (t.a[i]) if (t.a[i] == 1000) cnt[i]++; end
    lo = 60; hi = 0; foreach (cnt[i]) begin if (cnt[i] < lo) lo = cnt[i]; if (cnt[i] > hi) hi = cnt[i]; end
    $display("each element is high about half the time %s", !bad && lo >= 12 && hi <= 48 ? "PASS" : "FAIL");
    t.t = 4000; foreach (cnt[i]) cnt[i] = 0;
    for (int n = 0; n < 80; n++) begin void'(t.randomize()); foreach (t.a[i]) if (t.a[i] == 1000) cnt[i]++; end
    lo = 0; foreach (cnt[i]) if (cnt[i] == 0) lo++;   // 한 번도 1000이 되지 않은 자리(기대: 80번에 1/16씩이라 한 자리가 비는 확률은 0.6%)
    $display("a few high ones reach every position %s", lo <= 4 ? "PASS" : "FAIL");

    k = new; k.t = 32320; bad = 0;
    begin int ends, mid, big; ends = 0; mid = 0; big = 0;
      for (int n = 0; n < 20; n++) begin
        int s; s = 0; if (!k.randomize()) bad++;
        foreach (k.a[i]) begin int v; v = k.a[i] % 1000; s += k.a[i]; if (k.a[i] >= 1000) big++; if (v == 0 || v == 10) ends++; else mid++; end
        if (s != 32320) bad++;
      end
      // 32320 = 32개가 큰 쪽이고 나머지 320을 64개가 나눠 가진다(평균 5). 끝 값(0, 10)은 열한 값 가운데 둘이다
      $display("high count %s", !bad && big == 32 * 20 ? "PASS" : "FAIL");
      $display("inside a cluster, not only its ends %s", ends * 2 < mid ? "PASS" : "FAIL"); end

    f = new; f.t = 128 * 40; bad = 0;
    begin int c1, c5, cm, c200; c1 = 0; c5 = 0; cm = 0; c200 = 0;
      for (int n = 0; n < 20; n++) begin if (!f.randomize()) bad++; foreach (f.a[i]) case (f.a[i]) 1: c1++; 5: c5++; 200: c200++; default: cm++; endcase end
      $display("every piece appears %s", !bad && c1 > 20 && c5 > 20 && cm > 200 && c200 > 20 ? "PASS" : "FAIL"); end

    d = new; bad = 0; d.t = 96;
    void'(d.randomize() with { foreach (a[i]) a[i] == 2; });
    foreach (d.a[i]) if (i != 7 && i != 40) d.a[i].rand_mode(0);
    begin int seen; seen = 0;   // a[7] + a[40] == 24: (4, 20), (20, 4), (12, 12)
      d.t = 46 * 2 + 24;
      for (int n = 0; n < 60; n++) begin if (!d.randomize() || d.a[7] + d.a[40] != 24) bad++; seen |= d.a[7] == 4 ? 1 : d.a[7] == 20 ? 2 : d.a[7] == 12 ? 4 : 8; end
      $display("two open elements: every pair %s", !bad && seen == 7 ? "PASS" : "FAIL");
      seen = 0; d.t = 46 * 2 + 22;   // (2, 20), (20, 2), (10, 12), (12, 10), (11, 11)
      for (int n = 0; n < 100; n++) begin if (!d.randomize() || d.a[7] + d.a[40] != 22) bad++; seen |= d.a[7] == 2 ? 1 : d.a[7] == 20 ? 2 : d.a[7] == 10 ? 4 : d.a[7] == 12 ? 8 : d.a[7] == 11 ? 16 : 32; end
      $display("two open elements: five pairs %s", !bad && seen == 31 ? "PASS" : "FAIL"); end
  end
endmodule
