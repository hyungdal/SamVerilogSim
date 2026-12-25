// 마디를 먼저 굳히는 풀이, 큰 배열에서의 시간. 풀이 한 번이 묶음 전체에 비례하던 때는 원소 수의 제곱이어서
// 바이트 1024개의 합 16000이 호출당 3초, 100000이 8초였다(고치기 전 빌드는 이 파일의 첫 줄도 시간 안에 내지 못한다). 지금은 호출당 0.1초 안팎이다.
class By #(int N = 1024);
  rand bit [7:0] a[N]; int t;
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0; foreach (a[i]) s += a[i]; return s != t; endfunction
endclass
class Wd;   // 16비트 원소 2000개, 범위가 0에서 시작하지 않는다
  rand shortint unsigned a[2000]; longint t;
  constraint r { foreach (a[i]) a[i] inside {[1000:50000]}; }
  constraint c { a.sum() with (longint'(item)) == t; }
  function int check(); longint s = 0; int bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < 1000 || a[i] > 50000) bad++; end return bad + (s != t); endfunction
endclass
class Sg;   // 부호 있는 원소 1000개
  rand int a[1000]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-1000:1000]}; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -1000 || a[i] > 1000) bad++; end return bad + (s != t); endfunction
endclass
module top;
  initial begin
    By #(1024) b; By #(4096) h; Wd w; Sg g; int bad;
    b = new; bad = 0;
    repeat (4) begin b.t = 16000; if (!b.randomize() || b.check()) bad++; end
    repeat (4) begin b.t = 100000; if (!b.randomize() || b.check()) bad++; end
    repeat (2) begin b.t = 261000; if (!b.randomize() || b.check()) bad++; end   // 가장 큰 합(261120)에 가깝다
    $display("1024 bytes x 10 %s", bad ? "FAIL" : "PASS");

    h = new; bad = 0;
    h.t = 70000; if (!h.randomize() || h.check()) bad++;
    h.t = 500000; if (!h.randomize() || h.check()) bad++;
    h.t = 1044481; if (h.randomize()) bad++;   // 4096 * 255보다 1 크다
    $display("4096 bytes %s", bad ? "FAIL" : "PASS");

    w = new; bad = 0;
    w.t = 2000000; if (!w.randomize() || w.check()) bad++;     // 모두 1000
    w.t = 99999999; if (!w.randomize() || w.check()) bad++;
    $display("2000 words %s", bad ? "FAIL" : "PASS");

    g = new; bad = 0;
    g.t = -700000; if (!g.randomize() || g.check()) bad++;
    g.t = 999999; if (!g.randomize() || g.check()) bad++;
    $display("1000 signed %s", bad ? "FAIL" : "PASS");
  end
endmodule
