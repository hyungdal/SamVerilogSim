// 0에서 시작하지 않는 범위의 큰 합(마디 먼저 굳히기의 "왼쪽 <= 부모 - 오른쪽의 가장 작은 값" 회로를 값의 범위만큼 좁게 만든다)의 기본 동작.
// 양수에서 시작하는 범위, 음수뿐인 범위, 0을 걸친 범위에서 합과 범위가 맞는지, 호출마다 답이 달라지는지, 값이 양 끝으로 쏠리지 않는지를 본다.
class R #(int N = 300, int LO = 1, int HI = 2001);
  rand int a[N]; int t;
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  constraint c { a.sum() == t; }
  function int check();   // 0이면 맞다
    int s = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (a[i] < LO || a[i] > HI) bad++; end
    return bad + (s != t);
  endfunction
  function int ends(); int n = 0; foreach (a[i]) if (a[i] == LO || a[i] == HI) n++; return n; endfunction
endclass
module top;
  R #(300, 1, 2001) p; R #(300, -3000, -1000) m; R #(300, -1000, 1000) z; R #(500, 1000, 3000) q;
  initial begin
    int bad, diff, keep[300];
    p = new; bad = 0; diff = 0;
    for (int i = 0; i < 6; i++) begin
      p.t = 300 * 1001 + (i - 3) * 20000; if (!p.randomize() || p.check()) bad++;
      if (i) begin int d = 0; foreach (keep[j]) if (keep[j] != p.a[j]) d++; if (d > 100) diff++; end
      foreach (keep[j]) keep[j] = p.a[j];
    end
    $display("positive offset %s", bad ? "FAIL" : "PASS");
    $display("answers differ %s", diff == 5 ? "PASS" : "FAIL");
    p.t = 300 * 1001; void'(p.randomize());
    $display("not at the ends %s", p.check() == 0 && p.ends() < 30 ? "PASS" : "FAIL");

    m = new; bad = 0;
    for (int i = 0; i < 5; i++) begin m.t = -600000 + (i - 2) * 100000; if (!m.randomize() || m.check()) bad++; end
    $display("negative only %s", bad ? "FAIL" : "PASS");
    $display("negative not at the ends %s", m.ends() < 30 ? "PASS" : "FAIL");

    z = new; bad = 0;
    for (int i = 0; i < 5; i++) begin z.t = (i - 2) * 90000; if (!z.randomize() || z.check()) bad++; end
    z.t = 0; if (!z.randomize() || z.check()) bad++;
    begin int neg = 0, pos = 0; foreach (z.a[j]) begin if (z.a[j] < 0) neg++; if (z.a[j] > 0) pos++; end
      $display("across zero %s", bad ? "FAIL" : "PASS");
      $display("both signs %s", neg > 60 && pos > 60 ? "PASS" : "FAIL"); end

    q = new; bad = 0;
    for (int i = 0; i < 4; i++) begin q.t = 1000000 + i * 123457; if (!q.randomize() || q.check()) bad++; end
    $display("offset 1000 %s", bad ? "FAIL" : "PASS");
  end
endmodule
