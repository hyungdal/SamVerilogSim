// 큰 배열의 축약 제약, 경계와 실패: 빈 배열, 해가 하나뿐인 합(모두 0, 모두 최댓값), 넘쳐서 도는 좁은 합, 음수, 해가 없는 경우.
class S8;   // with 없이 더하면 원소 폭(8비트)에서 돈다
  rand byte unsigned a[];
  int n; byte unsigned k;
  constraint c { a.size() == n; a.sum() == k; }
  function bit ok(); byte unsigned s; s = 0; foreach (a[i]) s += a[i]; return a.size() == n && s == k; endfunction
endclass

class S32;
  rand byte unsigned a[];
  int n, k;
  constraint c { a.size() == n; a.sum() with (int'(item)) == k; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i]; return a.size() == n && s == k; endfunction
endclass

class Neg;  // 부호 있는 원소: 합이 음수다
  rand shortint a[60];
  constraint r { foreach (a[i]) a[i] inside {[-100:100]}; }
  constraint c { a.sum() with (int'(item)) == -5990; }
  function bit ok(); int s; s = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -100 || a[i] > 100) return 0; end return s == -5990; endfunction
endclass

class Sz;   // 크기도 난수: 합 때문에 크기가 정해진다(각 원소가 3 이하이고 합이 195면 65개 이상)
  rand bit [1:0] q[$];
  constraint c { q.size() inside {[60:70]}; q.sum() with (int'(item)) == 195; }
  function bit ok(); int s; s = 0; foreach (q[i]) s += q[i]; return s == 195 && q.size() >= 65 && q.size() <= 70; endfunction
endclass

module top;
  initial begin
    S8 s8; S32 s; Neg g; Sz z; int bad;
    s = new; bad = 0;
    // 빈 배열의 합은 0이다
    s.n = 0; s.k = 0; if (!s.randomize() || !s.ok()) bad++;
    s.n = 0; s.k = 1; if (s.randomize()) bad++;
    // 원소 하나
    s.n = 1; s.k = 255; if (!s.randomize() || s.a[0] != 255) bad++;
    s.n = 1; s.k = 256; if (s.randomize()) bad++;
    $display("empty and one %s", bad ? "FAIL" : "PASS");

    // 해가 하나뿐: 모두 0, 모두 255. 하나만 모자라도 된다
    bad = 0; s.n = 150;
    s.k = 0; if (!s.randomize() || !s.ok()) bad++; foreach (s.a[i]) if (s.a[i] != 0) bad++;
    s.k = 150 * 255; if (!s.randomize() || !s.ok()) bad++; foreach (s.a[i]) if (s.a[i] != 255) bad++;
    s.k = 150 * 255 - 1; if (!s.randomize() || !s.ok()) bad++;
    $display("forced %s", bad ? "FAIL" : "PASS");

    // 해가 없다: 가장 큰 합보다 1 크다, 음수다. 실패해도 값은 그대로다
    bad = 0; s.k = 150 * 255 - 1; void'(s.randomize());
    begin byte unsigned keep[]; keep = s.a;
      s.k = 150 * 255 + 1; if (s.randomize()) bad++;
      s.k = -1; if (s.randomize()) bad++;
      if (keep != s.a) bad++;
    end
    $display("infeasible %s", bad ? "FAIL" : "PASS");

    // 8비트에서 도는 합: 원소 300개면 어떤 값이든 된다
    s8 = new; bad = 0; s8.n = 300;
    s8.k = 0; if (!s8.randomize() || !s8.ok()) bad++;
    s8.k = 255; if (!s8.randomize() || !s8.ok()) bad++;
    s8.k = 100; repeat (3) if (!s8.randomize() || !s8.ok()) bad++;
    s8.n = 1; s8.k = 77; if (!s8.randomize() || s8.a[0] != 77) bad++;
    $display("wraps %s", bad ? "FAIL" : "PASS");

    g = new; bad = 0;
    repeat (2) if (!g.randomize() || !g.ok()) bad++;
    $display("negative %s", bad ? "FAIL" : "PASS");

    z = new; bad = 0;
    repeat (2) if (!z.randomize() || !z.ok()) bad++;
    $display("random size %s", bad ? "FAIL" : "PASS");
  end
endmodule
