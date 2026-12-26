// 빈 곳이 많은 값 집합의 큰 합(마디의 값을 "나올 수 있는 합의 집합" 안에서 고른다: CS::termSet, sumSet, candOf)의 기본 동작.
// `inside {1, 5, [40:60], 200}`인 바이트 256개와 1024개에서 합과 값이 맞는지, 호출마다 답이 달라지는지, 집합의 네 조각이 모두 나오는지를 본다.
// 고치기 전 빌드는 마디 고르기가 한도를 넘겨 1024개짜리가 시간 안에 끝나지 않는다.
class R #(int N = 256);
  rand bit [7:0] a[N]; int t;
  constraint r { foreach (a[i]) a[i] inside {1, 5, [40:60], 200}; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check();   // 0이면 맞다
    int s = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (!(a[i] inside {1, 5, [40:60], 200})) bad++; end
    return bad + (s != t);
  endfunction
  function int kinds();   // 나온 조각을 비트로: 1, 5, 40~60, 200
    int k = 0;
    foreach (a[i]) k |= a[i] == 1 ? 1 : a[i] == 5 ? 2 : a[i] == 200 ? 8 : 4;
    return k;
  endfunction
endclass
module top;
  R #(256) p; R #(1024) q;
  initial begin
    int bad, diff, keep[256];
    p = new; bad = 0; diff = 0;
    for (int i = 0; i < 8; i++) begin
      p.t = 12000 + i * 777; if (!p.randomize() || p.check()) bad++;
      if (i) begin int d; d = 0; foreach (keep[j]) if (keep[j] != p.a[j]) d++; if (d > 80) diff++; end
      foreach (keep[j]) keep[j] = p.a[j];
    end
    $display("256 bytes %s", bad ? "FAIL" : "PASS");
    $display("answers differ %s", diff == 7 ? "PASS" : "FAIL");
    p.t = 14000; void'(p.randomize());
    $display("all four pieces %s", p.check() == 0 && p.kinds() == 15 ? "PASS" : "FAIL");
    bad = 0;
    for (int i = 0; i < 4; i++) begin p.t = 14000; if (!p.randomize() || p.check()) bad++; end   // 같은 목표를 되풀이
    $display("same target %s", bad ? "FAIL" : "PASS");

    q = new; bad = 0;
    for (int i = 0; i < 3; i++) begin q.t = 50000 + i * 9001; if (!q.randomize() || q.check()) bad++; end
    $display("1024 bytes %s", bad ? "FAIL" : "PASS");
    $display("1024 pieces %s", q.kinds() == 15 ? "PASS" : "FAIL");
  end
endmodule
