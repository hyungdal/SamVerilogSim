// 마디를 먼저 굳히는 풀이와 부호: 음수가 되는 원소의 합(구간이 음수에서 시작한다), 부호 확장된 항, 음수뿐인 범위,
// 부호 있는 합의 가장 작은 값과 큰 값, 폭에서 잘려 도는 합(구간으로 셈할 수 없어 전의 방식으로 푼다: 답은 여전히 맞아야 한다).
class S;   // int 원소가 -50~50
  rand int a[300]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-50:50]}; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -50 || a[i] > 50) bad++; end return bad + (s != t); endfunction
endclass
class SB;  // 부호 있는 바이트를 int로 부호 확장해 더한다. 범위 제약이 없다(-128~127)
  rand byte a[200]; int t;
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0; foreach (a[i]) s += a[i]; return s != t; endfunction
endclass
class NG;  // 음수뿐인 범위
  rand shortint a[128]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-900:-100]}; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -900 || a[i] > -100) bad++; end return bad + (s != t); endfunction
endclass
class WR;  // with가 없어 8비트에서 도는 합: 원소의 실제 합은 k와 256으로 나눈 나머지만 같다
  rand bit [7:0] a[100]; bit [7:0] k;
  constraint c { a.sum() == k; }
  function int check(); bit [7:0] s = 0; foreach (a[i]) s += a[i]; return s != k; endfunction
endclass
class US;  // 같은 부호 있는 바이트를 부호 없이 더한다
  rand byte a[150]; int t;
  constraint c { a.sum() with (int'(unsigned'(item))) == t; }
  function int check(); int s = 0; foreach (a[i]) s += a[i] & 8'hff; return s != t; endfunction
endclass
module top;
  initial begin
    S s; SB sb; NG ng; WR wr; US us; int bad, neg, pos;
    s = new; bad = 0; neg = 0; pos = 0;
    for (int i = 0; i < 5; i++) begin
      s.t = -9000 + i * 4500; if (!s.randomize() || s.check()) bad++;
      if (i == 2) foreach (s.a[j]) begin if (s.a[j] < 0) neg++; if (s.a[j] > 0) pos++; end   // 합 0: 음수와 양수가 섞여야 한다
    end
    s.t = -15000; if (!s.randomize() || s.check()) bad++;   // 모두 -50
    s.t = 15000; if (!s.randomize() || s.check()) bad++;    // 모두 50
    s.t = 14999; if (!s.randomize() || s.check()) bad++;
    $display("signed range %s", bad ? "FAIL" : "PASS");
    $display("both signs %s", neg > 60 && pos > 60 ? "PASS" : "FAIL");
    bad = 0;
    s.t = 15001; if (s.randomize()) bad++;
    s.t = -15001; if (s.randomize()) bad++;
    s.t = 77; if (!s.randomize() || s.check()) bad++;
    $display("signed outside %s", bad ? "FAIL" : "PASS");

    sb = new; bad = 0;
    sb.t = -25600; if (!sb.randomize() || sb.check()) bad++;   // 모두 -128
    sb.t = 25400; if (!sb.randomize() || sb.check()) bad++;    // 모두 127
    sb.t = -3; if (!sb.randomize() || sb.check()) bad++;
    sb.t = 9000; if (!sb.randomize() || sb.check()) bad++;
    sb.t = -20000; if (!sb.randomize() || sb.check()) bad++;
    sb.t = 25401; if (sb.randomize()) bad++;
    $display("sign-extended bytes %s", bad ? "FAIL" : "PASS");

    ng = new; bad = 0;
    ng.t = -115200; if (!ng.randomize() || ng.check()) bad++;  // 모두 -900
    ng.t = -12800; if (!ng.randomize() || ng.check()) bad++;   // 모두 -100
    ng.t = -60000; if (!ng.randomize() || ng.check()) bad++;
    ng.t = -12799; if (ng.randomize()) bad++;
    ng.t = 0; if (ng.randomize()) bad++;
    $display("negative only %s", bad ? "FAIL" : "PASS");

    wr = new; bad = 0;
    wr.k = 8'd200; if (!wr.randomize() || wr.check()) bad++;
    wr.k = 8'd0; if (!wr.randomize() || wr.check()) bad++;
    wr.k = 8'd255; if (!wr.randomize() || wr.check()) bad++;
    $display("wrapping sum %s", bad ? "FAIL" : "PASS");

    us = new; bad = 0;
    us.t = 38250; if (!us.randomize() || us.check()) bad++;   // 모두 8'hff(-1)
    us.t = 0; if (!us.randomize() || us.check()) bad++;
    us.t = 20000; if (!us.randomize() || us.check()) bad++;
    us.t = 38251; if (us.randomize()) bad++;
    $display("unsigned cast %s", bad ? "FAIL" : "PASS");
  end
endmodule
