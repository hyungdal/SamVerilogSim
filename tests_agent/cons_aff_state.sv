// 항이 원소의 식인 합에서 호출 사이에 상태가 바뀌는 경우(세션 45): 목표, 식 안의 state 값(더하는 수와 곱하는 수), 원소의 rand_mode,
// constraint_mode, 큐의 크기, 범위의 끝이 호출마다 달라진다. 지난 호출의 기록(Memo)을 다시 쓰는 길에서도 답이 맞아야 한다.
class S;
  rand int b[100]; int t, k, c, lo, hi;
  constraint r { foreach (b[i]) b[i] inside {[lo:hi]}; }
  constraint a { b.sum() with (c * item - k) == t; }
  constraint z { b.sum() with (item + 1) == 100; }
  function int ok(); int x = 0; foreach (b[i]) begin if (b[i] < lo || b[i] > hi) return 0; x += c * b[i] - k; end return x == t; endfunction
endclass
class Q;
  rand int q[$]; int t;
  constraint c { foreach (q[i]) q[i] inside {[0:50]}; q.sum() with (item - 2) == t; }
  function int ok(); int x = 0; foreach (q[i]) begin if (q[i] < 0 || q[i] > 50) return 0; x += q[i] - 2; end return x == t; endfunction
endclass
module top;
  S s = new; Q q = new; int bad, i, x;
  initial begin
    s.z.constraint_mode(0); s.lo = -9; s.hi = 20; s.c = 1; s.k = 1;
    bad = 0; for (i = 0; i < 8; i++) begin s.t = 100 * i - 300; if (!s.randomize() || !s.ok()) bad++; end
    $display("target changes %s", bad ? "FAIL" : "PASS");
    bad = 0; s.t = 400; for (i = -3; i < 4; i++) begin s.k = i; if (!s.randomize() || !s.ok()) bad++; end
    $display("added constant changes %s", bad ? "FAIL" : "PASS");
    bad = 0; s.k = 2; for (i = 1; i < 5; i++) begin s.c = i; s.t = 300 * i - 200; if (!s.randomize() || !s.ok()) bad++; end
    s.c = 0; s.t = -200; if (!s.randomize() || !s.ok()) bad++; s.t = -199; if (s.randomize()) bad++;
    s.c = -1; s.t = 0; if (!s.randomize() || !s.ok()) bad++;
    $display("coefficient changes %s", bad ? "FAIL" : "PASS");
    bad = 0; s.c = 1; s.k = 1; s.t = 300;
    if (!s.randomize() || !s.ok()) bad++;
    for (i = 0; i < 100; i += 2) s.b[i].rand_mode(0);   // 짝수 자리는 지금 값으로 굳는다
    x = 0; for (i = 0; i < 100; i += 2) x += s.b[i];
    repeat (2) begin if (!s.randomize() || !s.ok()) bad++; for (i = 0; i < 100; i += 2) x -= s.b[i]; if (x != 0) bad++; x = 0; for (i = 0; i < 100; i += 2) x += s.b[i]; end
    s.b.rand_mode(0); if (!s.randomize() || !s.ok()) bad++;   // 모두 state: 지금 값이 맞으니 성공한다
    s.t = 301; if (s.randomize()) bad++;                       // 맞지 않으면 실패한다
    s.b.rand_mode(1); if (!s.randomize() || !s.ok()) bad++;
    $display("rand_mode changes %s", bad ? "FAIL" : "PASS");
    bad = 0; s.t = 250; s.z.constraint_mode(1);   // 두 합: Σb = 350, Σb = 0 → 풀 수 없다
    if (s.randomize()) bad++;
    s.t = -100; if (!s.randomize() || !s.ok()) bad++;
    s.a.constraint_mode(0); if (!s.randomize()) bad++; x = 0; foreach (s.b[j]) x += s.b[j] + 1; if (x != 100) bad++;
    s.a.constraint_mode(1); s.z.constraint_mode(0); s.t = 777; if (!s.randomize() || !s.ok()) bad++;
    $display("constraint_mode changes %s", bad ? "FAIL" : "PASS");
    bad = 0; s.t = 1500; s.lo = 10; s.hi = 30; if (!s.randomize() || !s.ok()) bad++;
    s.lo = 16; s.hi = 16; if (!s.randomize() || !s.ok()) bad++;
    s.lo = 17; s.hi = 40; if (s.randomize()) bad++;
    s.lo = -40; s.hi = 16; if (!s.randomize() || !s.ok()) bad++;
    $display("range changes %s", bad ? "FAIL" : "PASS");
    bad = 0;
    for (i = 0; i < 6; i++) begin
      q.q = {}; repeat (i * 20 + 1) q.q.push_back(0);
      q.t = 10 * (i * 20 + 1); if (!q.randomize() || !q.ok() || q.q.size() != i * 20 + 1) bad++;
    end
    q.q = {}; q.t = 0; if (!q.randomize() || !q.ok()) bad++;
    $display("queue size changes %s", bad ? "FAIL" : "PASS");
  end
endmodule
