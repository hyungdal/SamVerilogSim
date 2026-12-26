// 뺄셈이 낀 긴 식의 기본 동작(세션 48): 더하는 항과 빼는 항을 따로 묶어 트리 둘의 차로 푼다. int 64개(-9~20)에 번갈아 더하고 빼기, 앞쪽은 더하고 뒤쪽은 빼기(괄호),
// 단항 -로 시작하는 식, 상수와 상태 변수가 낀 식, 값이 구간에 열린 식, sum() 둘의 차에 변수를 더하고 뺀 식을 걸고 목표를 바꿔 가며 푼다. 고치기 전에는 16항부터 60초 안에 끝나지 않는다.
`define P(i) a[i] - a[i+1] + a[i+2] - a[i+3]
`define S(i) a[i] + a[i+1] + a[i+2] + a[i+3]
`define N(i) - a[i] - a[i+1] - a[i+2] - a[i+3]
`define P16(i) `P(i) + `P(i+4) + `P(i+8) + `P(i+12)
`define S16(i) `S(i) + `S(i+4) + `S(i+8) + `S(i+12)
`define ALT `P16(0) + `P16(16) + `P16(32) + `P16(48)
class B #(int M = 0);
  rand int a[64]; rand int c[64]; rand int x, y; int t, k;
  constraint r { foreach (a[i]) a[i] inside {[-9:20]}; foreach (c[i]) c[i] inside {[-9:20]}; x inside {[-50:50]}; y inside {[-50:50]}; }
  constraint e {
    if (M == 0) `ALT == t;
    if (M == 1) `S16(0) + `S16(16) - (`S16(32)) - (`S(48) + `S(52)) - (`S(56)) - a[60] - a[61] - (a[62] + a[63]) == t;
    if (M == 2) `N(0) `N(4) `N(8) `N(12) + `S(16) `N(20) + `S(24) `N(28) == t;
    if (M == 3) `P(0) - 5 + `P(4) + k - (`S(8)) - k * 2 + `P(12) + 7 == t;
    if (M == 4) { `ALT >= t; `ALT <= t + 3; }
    if (M == 5) a.sum() - c.sum() + x - y - a[3] + c[5] == t;
  }
  function int alt(); int s = 0; foreach (a[i]) s += i % 2 ? -a[i] : a[i]; return s; endfunction
  function int val();
    int s = 0;
    case (M)
      0, 4: return alt();
      1: begin foreach (a[i]) s += i < 32 ? a[i] : -a[i]; return s; end
      2: begin for (int i = 0; i < 32; i++) s += i / 4 == 4 || i / 4 == 6 ? a[i] : -a[i]; return s; end
      3: begin for (int i = 0; i < 16; i++) s += i >= 8 && i < 12 ? -a[i] : i % 2 ? -a[i] : a[i]; return s - 5 + k - k * 2 + 7; end
      default: return a.sum() - c.sum() + x - y - a[3] + c[5];
    endcase
  endfunction
  function int ok();
    foreach (a[i]) if (a[i] < -9 || a[i] > 20 || c[i] < -9 || c[i] > 20) return 0;
    return M == 4 ? val() >= t && val() <= t + 3 : val() == t;
  endfunction
endclass
module top;
  B #(0) m0 = new; B #(1) m1 = new; B #(2) m2 = new; B #(3) m3 = new; B #(4) m4 = new; B #(5) m5 = new;
  int bad, tg[4], seen[int];
  initial begin
    bad = 0; tg = '{37, -200, 0, 928};   // 928 = 32 * 20 + 32 * 9: 가장 큰 값(답이 하나)
    foreach (tg[j]) begin m0.t = tg[j]; repeat (3) begin if (!m0.randomize() || !m0.ok()) bad++; seen[m0.a[0] * 64 + m0.a[1]]++; end end
    if (seen.size() < 6) bad++;   // 호출마다 다른 답
    $display("alternating + and - %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{37, -200, 0, -928};
    foreach (tg[j]) begin m1.t = tg[j]; repeat (3) if (!m1.randomize() || !m1.ok()) bad++; end
    $display("front added, back subtracted in parentheses %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{37, -200, 0, 300};
    foreach (tg[j]) begin m2.t = tg[j]; repeat (3) if (!m2.randomize() || !m2.ok()) bad++; end
    $display("leading unary minus %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{37, -100, 0, 150};
    foreach (tg[j]) begin m3.t = tg[j]; m3.k = 11 * j - 4; repeat (3) if (!m3.randomize() || !m3.ok()) bad++; end
    $display("constants and state variables among the terms %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{37, -200, 0, 925};
    foreach (tg[j]) begin m4.t = tg[j]; repeat (3) if (!m4.randomize() || !m4.ok()) bad++; end
    $display("value in an interval %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{37, -200, 0, 1500};
    foreach (tg[j]) begin m5.t = tg[j]; repeat (3) if (!m5.randomize() || !m5.ok()) bad++; end
    $display("difference of two sums with more terms %s", bad ? "FAIL" : "PASS");
  end
endmodule
