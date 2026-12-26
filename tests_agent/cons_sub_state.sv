// 뺄셈이 낀 긴 식에서 호출 사이에 상태가 바뀌는 경우(세션 48): 목표 값, 원소의 범위(상태 변수), 식에 든 상태 변수(더하는 쪽과 빼는 쪽), rand_mode로 끈 원소(상태가 된다),
// constraint_mode, 동적 배열의 크기(식 밖의 원소가 늘고 준다), 풀 수 없다가 다시 풀리는 목표. 지난 호출의 기록(Memo)을 다시 쓰는 길에서도 답이 맞아야 한다.
`define P(i) a[i] - a[i+1] + a[i+2] - a[i+3]
`define P16(i) `P(i) + `P(i+4) + `P(i+8) + `P(i+12)
class C;
  rand int a[]; int t, lo, hi, k1, k2;
  constraint r { foreach (a[i]) a[i] inside {[lo:hi]}; }
  constraint c { `P16(0) + k1 + `P16(16) - k2 == t; }
  function int alt(); int v = 0; for (int i = 0; i < 32; i++) v += i % 2 ? -a[i] : a[i]; return v; endfunction
  function int ok(); foreach (a[i]) if (a[i] < lo || a[i] > hi) return 0; return alt() + k1 - k2 == t; endfunction
endclass
module top;
  C c = new; int bad, was[];
  initial begin
    c.a = new[32]; c.lo = 0; c.hi = 20;
    bad = 0; c.t = 0; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.t = 123; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.t = -317; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.t = 320; if (!c.randomize() || !c.ok()) bad++; c.t = 0; if (!c.randomize() || !c.ok()) bad++;
    $display("target changes %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 200; c.hi = 12; if (c.randomize()) bad++;           // 12까지로는 192가 가장 크다
    c.hi = 13; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.lo = -5; c.hi = 5; c.t = -160; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.lo = 3; c.hi = 3; c.t = 0; if (!c.randomize() || !c.ok()) bad++; c.t = 1; if (c.randomize()) bad++;
    $display("element range changes %s", bad ? "FAIL" : "PASS");
    bad = 0; c.lo = 0; c.hi = 20; c.t = 50; c.k1 = 1000; if (c.randomize()) bad++;
    c.k2 = 990; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.k1 = -300; c.k2 = 0; repeat (2) if (!c.randomize() || !c.ok()) bad++;   // 교대 합은 350이어야 한다: 320을 넘는다
    if (bad != 2) bad = 99; else bad = 0;
    c.k1 = -260; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.k1 = 0;
    $display("state variables among the terms %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 100; foreach (c.a[i]) c.a[i] = i % 2 ? 20 : 0;       // 끈 원소의 교대 합은 -20 * 14 = -280
    for (int i = 0; i < 28; i++) c.a[i].rand_mode(0);
    if (c.randomize()) bad++;                                            // 남은 넷으로는 -280 + 40까지다
    c.t = -250; repeat (3) begin if (!c.randomize() || !c.ok()) bad++; for (int i = 0; i < 28; i++) if (c.a[i] != (i % 2 ? 20 : 0)) bad++; end
    for (int i = 0; i < 28; i += 2) c.a[i].rand_mode(1);
    c.t = 41; if (c.randomize()) bad++;                                // 짝수 자리 열넷이 열려도 280 - 280 + 40까지다
    c.t = 30; repeat (2) begin if (!c.randomize() || !c.ok()) bad++; for (int i = 1; i < 28; i += 2) if (c.a[i] != 20) bad++; end
    c.a.rand_mode(1);
    $display("rand_mode turns elements into state %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 400; if (c.randomize()) bad++;
    c.c.constraint_mode(0); repeat (2) if (!c.randomize()) bad++; foreach (c.a[i]) if (c.a[i] < 0 || c.a[i] > 20) bad++;
    c.c.constraint_mode(1); if (c.randomize()) bad++; c.t = -40; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 77;
    c.a = new[40]; repeat (2) if (!c.randomize() || !c.ok() || c.a.size() != 40) bad++;   // 식 밖의 여덟은 범위만 지킨다
    c.a = new[32]; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.t = 321; was = c.a; if (c.randomize()) bad++; if (c.a != was) bad++;                // 실패한 호출은 원소를 바꾸지 않는다
    c.a = new[64]; c.t = -320; if (!c.randomize() || !c.ok()) bad++;
    $display("array size changes %s", bad ? "FAIL" : "PASS");
  end
endmodule
