// 0을 걸친 범위의 큰 합(덧셈 트리를 값의 범위만큼 좁게 만든다: 항의 범위는 절을 다 넣은 뒤에 본다)의 기본 동작.
// int 원소의 범위가 0을 걸칠 때, 합 제약을 범위 제약보다 먼저 적었을 때, 부호 있는 바이트·shortint를 int로 넓혀 더할 때 합과 범위가 맞는지, 호출마다 답이 달라지는지, 두 부호가 다 나오는지를 본다.
class Z #(int N = 600, int LO = -1000, int HI = 1000);
  rand int a[N]; int t;
  constraint c { a.sum() == t; }                                   // 합을 먼저 적는다: 범위는 뒤에 온다
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < LO || a[i] > HI) bad++; end return bad + (s != t); endfunction
endclass
class B;   // 부호 있는 좁은 원소를 넓혀 더한다
  rand byte b[200]; rand shortint h[100]; int tb, th;
  constraint cb { b.sum() with (int'(item)) == tb; }
  constraint ch { h.sum() with (int'(item)) == th; }
  constraint rh { foreach (h[i]) h[i] inside {[-300:300]}; }
  function int check(); int s = 0, u = 0, bad = 0; foreach (b[i]) s += b[i]; foreach (h[i]) begin u += h[i]; if (h[i] < -300 || h[i] > 300) bad++; end return bad + (s != tb) + (u != th); endfunction
endclass
module top;
  Z #(600, -1000, 1000) z; Z #(100, -7, 9) s; B b; Z #(1024, -1000, 1000) k;
  initial begin
    int bad, diff, keep[600], neg, pos;
    z = new; bad = 0; diff = 0;
    for (int i = 0; i < 6; i++) begin
      z.t = (i - 3) * 70000 + 13; if (!z.randomize() || z.check()) bad++;
      if (i) begin int d = 0; foreach (keep[j]) if (keep[j] != z.a[j]) d++; if (d > 300) diff++; end
      foreach (keep[j]) keep[j] = z.a[j];
    end
    $display("across zero %s", bad ? "FAIL" : "PASS");
    $display("answers differ %s", diff == 5 ? "PASS" : "FAIL");
    z.t = 0; bad = !z.randomize() || z.check(); neg = 0; pos = 0;
    foreach (z.a[j]) begin if (z.a[j] < 0) neg++; if (z.a[j] > 0) pos++; end
    $display("zero target %s", bad ? "FAIL" : "PASS");
    $display("both signs %s", neg > 150 && pos > 150 ? "PASS" : "FAIL");
    z.t = -600000; bad = !z.randomize() || z.check(); $display("smallest sum %s", bad ? "FAIL" : "PASS");
    z.t = 600000; bad = !z.randomize() || z.check(); $display("largest sum %s", bad ? "FAIL" : "PASS");

    k = new; k.t = 777; bad = !k.randomize() || k.check();   // 1024개: 원소의 부호 비트를 큰 값 쪽에서 0으로 두지 않으면 마디를 고르지 못해 끝나지 않는다
    $display("1024 elements %s", bad ? "FAIL" : "PASS");

    s = new; bad = 0;
    for (int i = -700; i <= 900; i += 100) begin s.t = i; if (!s.randomize() || s.check()) bad++; end
    $display("uneven range %s", bad ? "FAIL" : "PASS");

    b = new; bad = 0; neg = 0; pos = 0;
    for (int i = 0; i < 6; i++) begin
      b.tb = (i - 3) * 6000 + 5; b.th = (3 - i) * 7000 - 3; if (!b.randomize() || b.check()) bad++;
      foreach (b.b[j]) begin if (b.b[j] < 0) neg++; if (b.b[j] > 0) pos++; end
    end
    $display("signed bytes and shorts %s", bad ? "FAIL" : "PASS");
    $display("byte signs %s", neg > 200 && pos > 200 ? "PASS" : "FAIL");
    b.tb = -128 * 200; b.th = 300 * 100; bad = !b.randomize() || b.check(); $display("byte extremes %s", bad ? "FAIL" : "PASS");
  end
endmodule
