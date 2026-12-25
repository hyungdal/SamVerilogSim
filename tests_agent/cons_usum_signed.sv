// 부호 있는 원소의 unique와 합: 부호 확장된 항(가장 작은 합이 음수), 부호 없이 본 같은 원소(`unsigned'`),
// 원소의 폭에서 도는 합, 넓은 원소(shortint), 부호 있는 것과 없는 것의 합을 함께 건 경우.
class S8;
  rand byte a[40]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  function bit ok(); int t; t = 0; foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end return t == k; endfunction
endclass
class Z8;   // 같은 비트를 부호 없이 더한다
  rand byte a[40]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(unsigned'(item))) == k; }
  function bit ok(); int t; t = 0; foreach (a[i]) begin t += a[i] & 8'hff; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end return t == k; endfunction
endclass
class W4;   // 4비트 부호 있는 원소 12개, 합도 4비트
  rand bit signed [3:0] a[12]; bit signed [3:0] k;
  constraint u { unique {a}; }
  constraint s { a.sum() == k; }
  function bit ok(); bit signed [3:0] t; t = 0; foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end return t == k; endfunction
endclass
class S16;
  rand shortint a[30]; longint k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (longint'(item)) == k; }
  function bit ok(); longint t; t = 0; foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end return t == k; endfunction
endclass
class Both; // 두 합을 함께: 부호 있는 합과 부호 없는 합의 차는 음수인 원소 수 * 256이다
  rand byte a[16]; int ks, ku;
  constraint u { unique {a}; }
  constraint s1 { a.sum() with (int'(item)) == ks; }
  constraint s2 { a.sum() with (int'(unsigned'(item))) == ku; }
  function int negs(); int n; n = 0; foreach (a[i]) if (a[i] < 0) n++; return n; endfunction
  function bit ok(); int t, v; t = 0; v = 0; foreach (a[i]) begin t += a[i]; v += a[i] & 8'hff; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end return t == ks && v == ku; endfunction
endclass
module top;
  initial begin
    S8 s; Z8 z; W4 w; S16 h; Both b; int bad, mn;
    s = new; bad = 0; mn = 0; for (int i = 0; i < 40; i++) mn += -128 + i;   // -128 … -89
    s.k = mn; if (!s.randomize() || !s.ok()) bad++; foreach (s.a[i]) if (s.a[i] > -89) bad++;
    s.k = mn + 15; if (!s.randomize() || !s.ok()) bad++; foreach (s.a[i]) if (s.a[i] > -89 + 15) bad++;
    s.k = mn - 1; if (s.randomize()) bad++;
    s.k = -mn - 40; if (!s.randomize() || !s.ok()) bad++; foreach (s.a[i]) if (s.a[i] < 88) bad++;   // 가장 큰 합: 88 … 127
    s.k = -mn - 39; if (s.randomize()) bad++;
    s.k = 0; repeat (2) if (!s.randomize() || !s.ok()) bad++;
    s.k = -700; if (!s.randomize() || !s.ok()) bad++;
    $display("signed bytes %s", bad ? "FAIL" : "PASS");

    z = new; bad = 0;
    z.k = 780; if (!z.randomize() || !z.ok()) bad++; foreach (z.a[i]) if (z.a[i] < 0 || z.a[i] > 39) bad++;
    z.k = 790; if (!z.randomize() || !z.ok()) bad++; foreach (z.a[i]) if (z.a[i] < 0 || z.a[i] > 49) bad++;
    z.k = 779; if (z.randomize()) bad++;
    z.k = 255 * 40 - 780; if (!z.randomize() || !z.ok()) bad++; foreach (z.a[i]) if (z.a[i] >= 0) bad++;   // 부호 없이 216 … 255: 모두 음수다
    z.k = 5000; if (!z.randomize() || !z.ok()) bad++;
    $display("signed bytes summed unsigned %s", bad ? "FAIL" : "PASS");

    w = new; bad = 0;
    for (int k = -8; k < 8; k += 3) begin w.k = k; if (!w.randomize() || !w.ok()) bad++; end
    $display("4-bit signed, own width %s", bad ? "FAIL" : "PASS");

    h = new; bad = 0;
    h.k = -32768 * 30 + 435; if (!h.randomize() || !h.ok()) bad++;
    h.k = -32768 * 30 + 440; if (!h.randomize() || !h.ok()) bad++;
    h.k = -32768 * 30 + 434; if (h.randomize()) bad++;
    h.k = 12345; if (!h.randomize() || !h.ok()) bad++;
    h.k = 32767 * 30 - 436; if (!h.randomize() || !h.ok()) bad++;
    $display("shortint %s", bad ? "FAIL" : "PASS");

    b = new; bad = 0;
    b.ks = 200; b.ku = 200 + 256 * 5; if (!b.randomize() || !b.ok() || b.negs() != 5) bad++;
    b.ks = -1000; b.ku = -1000 + 256 * 12; if (!b.randomize() || !b.ok() || b.negs() != 12) bad++;
    b.ks = 120; b.ku = 120; if (!b.randomize() || !b.ok() || b.negs() != 0) bad++;   // 0 … 15뿐이다
    b.ks = 120; b.ku = 121; if (b.randomize()) bad++;
    b.ks = 100; b.ku = 100 + 256 * 17; if (b.randomize()) bad++;
    $display("signed and unsigned sums together %s", bad ? "FAIL" : "PASS");
  end
endmodule
