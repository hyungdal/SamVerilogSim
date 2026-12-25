// 긴 덧셈 제약의 경계: 묶어 더하기가 시작되는 항 수(3개와 4개), 해가 하나뿐인 합, 해가 없는 합(값이 그대로 남는다),
// 좁은 폭에서 도는 합(문맥 폭 8비트, 연결식 안의 자기 결정 폭), 음수 항, 항 가운데의 상수.
class N3;   // 항 셋: 일렬로 더한다
  rand byte unsigned a[3]; int k;
  constraint c { a[0] + a[1] + a[2] == k; }
  function bit ok(); return a[0] + a[1] + a[2] == k; endfunction
endclass
class N4;   // 항 넷: 묶어 더한다
  rand byte unsigned a[4]; int k;
  constraint c { a[0] + a[1] + a[2] + a[3] == k; }
  function bit ok(); return a[0] + a[1] + a[2] + a[3] == k; endfunction
endclass
class W8;   // 모든 항과 비교 대상이 8비트: 합은 8비트에서 돈다
  rand byte unsigned a[9]; byte unsigned k;
  constraint big { foreach (a[i]) a[i] >= 200; }
  constraint c { a[0] + a[1] + a[2] + a[3] + a[4] + a[5] + a[6] + a[7] + a[8] == k; }
  function bit ok(); byte unsigned s; s = 0; foreach (a[i]) begin s += a[i]; if (a[i] < 200) return 0; end return s == k; endfunction
endclass
class Cat;  // 연결식의 피연산자는 자기 폭(4비트)으로 계산된다: 합이 4비트에서 돈다
  rand bit [3:0] a[6]; bit [3:0] k;
  constraint big { foreach (a[i]) a[i] >= 12; }
  constraint c { {a[0] + a[1] + a[2] + a[3] + a[4] + a[5]} == k; }
  function bit ok(); bit [3:0] s; s = 0; foreach (a[i]) begin s += a[i]; if (a[i] < 12) return 0; end return s == k; endfunction
endclass
class Neg;  // 부호 있는 항: 합이 음수다
  rand shortint a[7];
  constraint r { foreach (a[i]) a[i] inside {[-100:100]}; }
  constraint c { a[0] + a[1] + a[2] + a[3] + a[4] + a[5] + a[6] == -650; }
  function bit ok(); int s; s = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -100 || a[i] > 100) return 0; end return s == -650; endfunction
endclass
class Kon;  // 상수와 상태 변수가 항 사이에 끼어 있다
  rand byte unsigned a[4]; int st;
  constraint c { a[0] + 1000 + a[1] + st + a[2] + 7 + a[3] == 1500; }
  function bit ok(); return a[0] + a[1] + a[2] + a[3] + 1007 + st == 1500; endfunction
endclass
module top;
  initial begin
    N3 n3; N4 n4; W8 w; Cat ct; Neg g; Kon kn; int bad; byte unsigned keep[4];
    n3 = new; n4 = new; bad = 0;
    n3.k = 0; if (!n3.randomize() || n3.a[0] || n3.a[1] || n3.a[2]) bad++;
    n3.k = 765; if (!n3.randomize() || !n3.ok()) bad++;
    n3.k = 766; if (n3.randomize()) bad++;
    n3.k = 400; repeat (5) if (!n3.randomize() || !n3.ok()) bad++;
    $display("three %s", bad ? "FAIL" : "PASS");
    bad = 0;
    n4.k = 0; if (!n4.randomize() || !n4.ok()) bad++; foreach (n4.a[i]) if (n4.a[i] != 0) bad++;
    n4.k = 1020; if (!n4.randomize() || !n4.ok()) bad++; foreach (n4.a[i]) if (n4.a[i] != 255) bad++;
    n4.k = 1019; if (!n4.randomize() || !n4.ok()) bad++;
    n4.k = 1; repeat (5) if (!n4.randomize() || !n4.ok()) bad++;
    $display("four forced %s", bad ? "FAIL" : "PASS");
    bad = 0; n4.k = 500; void'(n4.randomize()); keep = n4.a;
    n4.k = 1021; if (n4.randomize()) bad++;
    n4.k = -1; if (n4.randomize()) bad++;
    if (keep != n4.a) bad++;
    $display("four infeasible %s", bad ? "FAIL" : "PASS");
    w = new; bad = 0;   // 9개가 모두 200 이상이면 실제 합은 1800 이상이지만 8비트에서는 어떤 값이든 된다
    w.k = 0; if (!w.randomize() || !w.ok()) bad++;
    w.k = 255; if (!w.randomize() || !w.ok()) bad++;
    w.k = 9; repeat (3) if (!w.randomize() || !w.ok()) bad++;
    $display("wraps in 8 bits %s", bad ? "FAIL" : "PASS");
    ct = new; bad = 0;
    for (int k = 0; k < 16; k += 5) begin ct.k = k; if (!ct.randomize() || !ct.ok()) bad++; end
    $display("wraps in concat %s", bad ? "FAIL" : "PASS");
    g = new; bad = 0;
    repeat (4) if (!g.randomize() || !g.ok()) bad++;
    $display("negative %s", bad ? "FAIL" : "PASS");
    kn = new; bad = 0;
    kn.st = 0; repeat (3) if (!kn.randomize() || !kn.ok()) bad++;
    kn.st = 493; if (!kn.randomize() || !kn.ok()) bad++; foreach (kn.a[i]) if (kn.a[i] != 0) bad++;
    kn.st = -527; if (!kn.randomize() || !kn.ok()) bad++; foreach (kn.a[i]) if (kn.a[i] != 255) bad++;
    kn.st = 494; if (kn.randomize()) bad++;
    $display("constants between %s", bad ? "FAIL" : "PASS");
  end
endmodule
