// 마디를 먼저 굳히는 풀이의 경계: 가장 작은 합과 가장 큰 합(해가 하나뿐), 그 안쪽으로 1, 바깥으로 1(실패하고 값이 남는다),
// 0에서 시작하지 않는 원소 범위, 이 풀이를 쓰기 시작하는 크기 앞뒤(항 31, 32, 33개)와 둘씩 묶이지 않는 개수(77, 1000개).
class R #(int N = 256, int LO = 0, int HI = 255);
  rand bit [7:0] a[N]; int t;
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check();   // 0이면 맞다
    int s = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (a[i] < LO || a[i] > HI) bad++; end
    return bad + (s != t);
  endfunction
endclass
module top;
  R #(256, 0, 255) f; R #(256, 10, 100) g; R #(31) n31; R #(32) n32; R #(33) n33; R #(77, 3, 200) n77; R #(1000, 1, 9) n1000;
  initial begin
    int bad, keep;
    f = new; bad = 0;
    f.t = 0; if (!f.randomize() || f.check()) bad++;                    // 모두 0
    f.t = 65280; if (!f.randomize() || f.check()) bad++;                // 모두 255
    f.t = 1; if (!f.randomize() || f.check()) bad++;
    f.t = 65279; if (!f.randomize() || f.check()) bad++;
    $display("extremes %s", bad ? "FAIL" : "PASS");
    bad = 0; keep = f.a[17];
    f.t = 65281; if (f.randomize()) bad++; if (f.a[17] != keep) bad++;  // 가장 큰 합보다 1 크다
    f.t = -1; if (f.randomize()) bad++; if (f.a[17] != keep) bad++;
    f.t = 32000; if (!f.randomize() || f.check()) bad++;                // 실패한 뒤에도 다시 풀린다
    $display("outside %s", bad ? "FAIL" : "PASS");

    g = new; bad = 0;   // 원소가 10~100: 합은 2560~25600
    g.t = 2560; if (!g.randomize() || g.check()) bad++;
    g.t = 25600; if (!g.randomize() || g.check()) bad++;
    g.t = 2561; if (!g.randomize() || g.check()) bad++;
    g.t = 25599; if (!g.randomize() || g.check()) bad++;
    g.t = 14000; if (!g.randomize() || g.check()) bad++;
    g.t = 2559; if (g.randomize()) bad++;
    g.t = 25601; if (g.randomize()) bad++;
    $display("offset range %s", bad ? "FAIL" : "PASS");

    n31 = new; n32 = new; n33 = new; bad = 0;
    foreach (n31.a[i]) ;
    for (int t = 0; t <= 7905; t += 527) begin n31.t = t; if (!n31.randomize() || n31.check()) bad++; end
    for (int t = 0; t <= 8160; t += 544) begin n32.t = t; if (!n32.randomize() || n32.check()) bad++; end
    for (int t = 0; t <= 8415; t += 561) begin n33.t = t; if (!n33.randomize() || n33.check()) bad++; end
    n31.t = 7906; if (n31.randomize()) bad++;
    n32.t = 8161; if (n32.randomize()) bad++;
    n33.t = 8416; if (n33.randomize()) bad++;
    $display("31, 32, 33 terms %s", bad ? "FAIL" : "PASS");

    n77 = new; n1000 = new; bad = 0;
    n77.t = 231; if (!n77.randomize() || n77.check()) bad++;
    n77.t = 15400; if (!n77.randomize() || n77.check()) bad++;
    n77.t = 7000; if (!n77.randomize() || n77.check()) bad++;
    n77.t = 230; if (n77.randomize()) bad++;
    n1000.t = 1000; if (!n1000.randomize() || n1000.check()) bad++;
    n1000.t = 9000; if (!n1000.randomize() || n1000.check()) bad++;
    n1000.t = 4321; if (!n1000.randomize() || n1000.check()) bad++;
    n1000.t = 9001; if (n1000.randomize()) bad++;
    $display("77 and 1000 terms %s", bad ? "FAIL" : "PASS");
  end
endmodule
