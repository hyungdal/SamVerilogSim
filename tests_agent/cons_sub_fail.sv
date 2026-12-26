// 뺄셈이 낀 긴 식의 실패(세션 48): 닿지 않는 목표(가장 큰 값 + 1, 가장 작은 값 - 1), 홀짝이 안 맞는 목표(모든 원소가 짝수), x가 낀 항과 목표, 식에 든 sum()의 원소가 x, 다른 제약과의 충돌,
// 빈 범위, 같은 원소를 더하고 빼서 0이 되는 식의 0 아닌 목표, 뜻이 같은 두 식의 다른 목표. 실패한 호출은 원소를 바꾸지 않고, 목표를 바꾸면 다시 풀린다.
`define P(i) a[i] - a[i+1] + a[i+2] - a[i+3]
`define P16(i) `P(i) + `P(i+4) + `P(i+8) + `P(i+12)
`define ALT `P16(0) + `P16(16) + `P16(32) + `P16(48)
`define Z(i) a[i] - a[i+1] - a[i] + a[i+1]
`define Z8(i) `Z(i) + `Z(i+2) + `Z(i+4) + `Z(i+6)
class F #(int M = 0);
  rand int a[64]; rand logic [31:0] l[4]; int t, lo = 0, hi = 20; logic [31:0] xk; logic signed [31:0] xt;
  constraint r { foreach (a[i]) a[i] inside {[lo:hi]}; }
  constraint e {
    if (M == 0) `ALT == t;
    if (M == 1) { `ALT == t; foreach (a[i]) a[i] % 2 == 0; }
    if (M == 2) `P16(0) - xk + `P16(16) == t;
    if (M == 3) `ALT == xt;
    if (M == 4) { `ALT == t; a[0] + a[2] < a[1] + a[3]; a[1] == 0; a[3] == 0; }
    if (M == 5) `Z8(0) + `Z8(8) + `Z8(16) + `Z8(24) + `Z8(32) + `Z8(40) + `Z8(48) + `Z8(56) == t;
    if (M == 7) { `P16(0) - l.sum() + a[16] - a[17] == t; foreach (l[i]) if (i != 2) l[i] < 10; }
    if (M == 6) { `ALT == t; - a[1] + a[0] + `P16(4) + `P16(20) + `P16(36) - (a[3] - a[2]) + `P(52) + `P(56) + `P(60) == t + 1; }
  }
  function int alt(); int v = 0; foreach (a[i]) v += i % 2 ? -a[i] : a[i]; return v; endfunction
endclass
module top;
  F #(0) f0 = new; F #(1) f1 = new; F #(2) f2 = new; F #(3) f3 = new; F #(4) f4 = new; F #(5) f5 = new; F #(6) f6 = new; F #(7) f7 = new;
  int bad, was[64];
  initial begin
    bad = 0; f0.t = 640; if (!f0.randomize() || f0.alt() != 640) bad++; was = f0.a;
    f0.t = 641; if (f0.randomize()) bad++; if (f0.a != was) bad++;
    f0.t = -641; if (f0.randomize()) bad++; if (f0.a != was) bad++;
    f0.t = -640; if (!f0.randomize() || f0.alt() != -640) bad++;
    $display("target out of reach %s", bad ? "FAIL" : "PASS");
    bad = 0; f1.t = 101; if (f1.randomize()) bad++; f1.t = 100; if (!f1.randomize() || f1.alt() != 100) bad++; f1.t = -99; if (f1.randomize()) bad++;
    $display("parity does not match %s", bad ? "FAIL" : "PASS");
    bad = 0; f2.t = 5; f2.xk = 32'bx; if (f2.randomize()) bad++; f2.xk = 32'h0000_00z0; if (f2.randomize()) bad++;
    f2.xk = 7; if (!f2.randomize()) bad++;
    f3.xt = 'x; if (f3.randomize()) bad++; f3.xt = -3; if (!f3.randomize() || f3.alt() != -3) bad++;
    $display("x in a term and in the target %s", bad ? "FAIL" : "PASS");
    bad = 0; f7.t = 20; repeat (2) if (!f7.randomize() || f7.a[0] - f7.a[1] + f7.a[2] - f7.a[3] + f7.a[4] - f7.a[5] + f7.a[6] - f7.a[7] + f7.a[8] - f7.a[9] + f7.a[10] - f7.a[11] + f7.a[12] - f7.a[13] + f7.a[14] - f7.a[15] - f7.l.sum() + f7.a[16] - f7.a[17] != 20) bad++;
    f7.l[2] = 32'bx; f7.l[2].rand_mode(0); if (f7.randomize()) bad++;   // 상태가 된 원소가 x다: 식 전체가 x라 해가 없다
    f7.l[2] = 4; if (!f7.randomize() || f7.l[2] != 4) bad++;
    $display("x in an element of a sum inside the expression %s", bad ? "FAIL" : "PASS");
    bad = 0; f4.t = 0; if (f4.randomize()) bad++;   // a[0] + a[2] < 0은 0 이상인 원소로는 안 된다
    $display("conflict with another constraint %s", bad ? "FAIL" : "PASS");
    bad = 0; f0.t = 0; f0.lo = 5; f0.hi = 4; was = f0.a; if (f0.randomize()) bad++; if (f0.a != was) bad++;
    f0.hi = 5; if (!f0.randomize() || f0.alt() != 0) bad++;
    $display("empty range %s", bad ? "FAIL" : "PASS");
    bad = 0; f5.t = 1; if (f5.randomize()) bad++; f5.t = -1; if (f5.randomize()) bad++; f5.t = 0; repeat (2) if (!f5.randomize()) bad++;
    $display("terms that cancel: only zero %s", bad ? "FAIL" : "PASS");
    bad = 0; f6.t = 12; if (f6.randomize()) bad++; f6.t = -300; if (f6.randomize()) bad++;
    $display("the same expression with two targets %s", bad ? "FAIL" : "PASS");
  end
endmodule
