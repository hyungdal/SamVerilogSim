// 셈으로 뽑는 unique와 합의 경계: 해가 한 집합뿐인 가장 작은 합과 가장 큰 합, 그 한 칸 안쪽(집합이 하나뿐이다),
// 값의 가짓수와 같은 원소 수(순열), 원소의 범위가 0에서 시작하지 않는 경우의 아래 끝과 위 끝, 폭에서 잘려 도는 합(셈으로 뽑지 않는다).
class U #(int N = 4, int W = 4);
  rand bit [W-1:0] a[N]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
  function int cnt(int v); int n; n = 0; foreach (a[i]) if (a[i] == v) n++; return n; endfunction
  function int mx(); int m; m = 0; foreach (a[i]) if (a[i] > m) m = a[i]; return m; endfunction
  function int mn(); int m; m = 1 << 30; foreach (a[i]) if (a[i] < m) m = a[i]; return m; endfunction
endclass
class R extends U #(60, 8);
  constraint r { foreach (a[i]) a[i] inside {[100:200]}; }
endclass
class Wr;
  rand bit [7:0] a[40]; bit [7:0] k;
  constraint u { unique {a}; }
  constraint s { a.sum() == k; }
  function bit ok();
    bit [7:0] t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
endclass
module top;
  initial begin
    U #(70, 7) c; U #(64, 6) p; R r; Wr w; int bad;
    c = new; bad = 0;
    c.k = 2415; if (!c.randomize() || !c.ok() || c.mx() != 69) bad++;
    $display("smallest sum %s", bad ? "FAIL" : "PASS"); bad = 0;
    c.k = 2416; if (!c.randomize() || !c.ok() || c.mx() != 70 || c.cnt(69) != 0) bad++;
    $display("smallest sum + 1 %s", bad ? "FAIL" : "PASS"); bad = 0;
    c.k = 127 * 70 - 2415; if (!c.randomize() || !c.ok() || c.mn() != 58) bad++;
    $display("largest sum %s", bad ? "FAIL" : "PASS"); bad = 0;
    c.k = 127 * 70 - 2416; if (!c.randomize() || !c.ok() || c.mn() != 57 || c.cnt(58) != 0) bad++;
    $display("largest sum - 1 %s", bad ? "FAIL" : "PASS"); bad = 0;
    p = new; p.k = 2016; if (!p.randomize() || !p.ok()) bad++;
    $display("permutation %s", bad ? "FAIL" : "PASS"); bad = 0;
    r = new;
    r.k = 60 * 100 + 1770 + 10; if (!r.randomize() || !r.ok() || r.mn() != 100 || r.mx() > 170) bad++;
    $display("range, low end %s", bad ? "FAIL" : "PASS"); bad = 0;
    r.k = 60 * 200 - 1770 - 10; if (!r.randomize() || !r.ok() || r.mx() != 200 || r.mn() < 130) bad++;
    $display("range, high end %s", bad ? "FAIL" : "PASS"); bad = 0;
    r.k = 60 * 100 + 1770; if (!r.randomize() || !r.ok() || r.mx() != 159) bad++;
    r.k = 60 * 200 - 1770; if (!r.randomize() || !r.ok() || r.mn() != 141) bad++;
    $display("range, exact ends %s", bad ? "FAIL" : "PASS"); bad = 0;
    w = new;
    w.k = 8'd77; if (!w.randomize() || !w.ok()) bad++;
    w.k = 8'd0; if (!w.randomize() || !w.ok()) bad++;
    $display("wrapping sum %s", bad ? "FAIL" : "PASS");
  end
endmodule
