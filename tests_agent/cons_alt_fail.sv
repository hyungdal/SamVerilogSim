// 두 갈래가 모두 원소의 식인 합의 실패와, 모으지 않는 꼴(세션 50). 풀 수 없는 것: 닿지 않는 목표, 홀짝이 안 맞는 목표(두 갈래가 2배와 -2배), 다른 제약과의 충돌,
// 갈래를 가르는 조건의 x, 갈래의 상수의 x. 실패한 호출은 원소를 바꾸지 않고, 목표를 고치면 다시 풀린다.
// 원소가 겹치는 갈래(`(c ? item : -item) + item`)와 난수 조건(`item > 0 ? item : -item`)은 모으지 않고 전처럼 풀지만 답은 맞아야 한다.
class F #(int M = 0);
  rand int b[100]; int t; logic [31:0] xk;
  constraint r { foreach (b[i]) b[i] inside {[-9:20]}; }
  constraint c {
    if (M == 0) b.sum() with (item.index % 2 ? item : -item) == t;
    if (M == 1) b.sum() with (item.index % 2 ? 2 * item : -2 * item) == t;
    if (M == 2) { b.sum() with (item.index < 50 ? item : -item) == t; foreach (b[i]) if (i >= 50) b[i] > 0; }
    if (M == 3) b.sum() with (item.index < xk ? item : -item) == t;
    if (M == 4) b.sum() with (item.index % 2 ? item + xk : -item) == t;
  }
endclass
class Small #(int M = 0);   // 원소가 적어 전의 방식으로도 금방 풀린다
  rand bit signed [4:0] b[6]; int t;
  constraint c {
    if (M == 0) b.sum() with ((item.index % 2 ? int'(item) : -int'(item)) + item) == t;
    if (M == 1) b.sum() with (item > 0 ? int'(item) : -int'(item)) == t;
    if (M == 2) b.sum() with (item.index % 2 ? int'(item) : int'(b[0])) == t;
  }
  function int f(int x, int i);
    case (M) 0: return (i % 2 ? x : -x) + x; 1: return x > 0 ? x : -x; default: return i % 2 ? x : int'(b[0]); endcase
  endfunction
  function int ok(); int s = 0; foreach (b[i]) s += f(b[i], i); return s == t; endfunction
endclass
module top;
  F #(0) f0 = new; F #(1) f1 = new; F #(2) f2 = new; F #(3) f3 = new; F #(4) f4 = new; Small #(0) s0 = new; Small #(1) s1 = new; Small #(2) s2 = new;
  int bad, keep[100];
  function automatic int alt(int b[100]); int s = 0; foreach (b[i]) s += i % 2 ? b[i] : -b[i]; return s; endfunction
  initial begin
    bad = 0; f0.t = 5; if (!f0.randomize() || alt(f0.b) != 5) bad++; keep = f0.b;
    f0.t = 1451; if (f0.randomize()) bad++; f0.t = -1451; if (f0.randomize()) bad++; f0.t = 1 << 30; if (f0.randomize()) bad++;
    if (f0.b != keep) bad++;                       // 실패한 호출은 값을 바꾸지 않는다
    f0.t = -1450; if (!f0.randomize() || alt(f0.b) != -1450) bad++;
    $display("target out of reach %s", bad ? "FAIL" : "PASS");
    bad = 0; f1.t = 101; if (f1.randomize()) bad++; f1.t = -1; if (f1.randomize()) bad++; f1.t = 100; if (!f1.randomize() || 2 * alt(f1.b) != 100) bad++;
    $display("parity does not match %s", bad ? "FAIL" : "PASS");
    bad = 0; f2.t = 951; if (f2.randomize()) bad++; f2.t = 950; if (!f2.randomize()) bad++;      // 뒤쪽은 1 이상이라 많아야 50 * 20 - 50
    for (int i = 0; i < 100; i++) if (f2.b[i] != (i < 50 ? 20 : 1)) bad++;
    $display("conflict with another constraint %s", bad ? "FAIL" : "PASS");
    bad = 0; f3.t = 10; f3.xk = 'x; if (f3.randomize()) bad++; f3.xk = 32'bx00; if (f3.randomize()) bad++; f3.xk = 30; if (!f3.randomize()) bad++;
    f4.t = 10; f4.xk = 'x; if (f4.randomize()) bad++; f4.xk = 2; if (!f4.randomize() || alt(f4.b) + 100 != 10) bad++;
    $display("x in the condition and in a branch %s", bad ? "FAIL" : "PASS");
    bad = 0; s0.t = 40; repeat (3) if (!s0.randomize() || !s0.ok()) bad++; s0.t = 3 * 30 + 2; if (s0.randomize()) bad++;   // 홀수 자리만 2배로 남는다
    $display("branches that share elements %s", bad ? "FAIL" : "PASS");
    bad = 0; s1.t = 50; repeat (3) if (!s1.randomize() || !s1.ok()) bad++; s1.t = -1; if (s1.randomize()) bad++; s1.t = 6 * 16 + 1; if (s1.randomize()) bad++;
    $display("random condition %s", bad ? "FAIL" : "PASS");
    bad = 0; s2.t = -20; repeat (3) if (!s2.randomize() || !s2.ok()) bad++; s2.t = 3 * 15 + 3 * 15 + 1; if (s2.randomize()) bad++;
    $display("a branch that reads another element %s", bad ? "FAIL" : "PASS");
  end
endmodule
