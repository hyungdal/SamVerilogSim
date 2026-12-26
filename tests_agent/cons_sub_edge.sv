// 뺄셈이 낀 긴 식의 경계(세션 48): 항이 꼭 넷(묶기 시작하는 수)과 셋(전처럼 일렬), 8비트에서 잘려 도는 차, 부호 없는 원소의 음수 결과(32비트 문맥), 같은 원소가 양쪽에 나오는 식,
// 한 원소가 두 번 나오는 식, 모두 빼는 식, 겹겹의 괄호 `a - (b - (c - (d - e)))`, 64비트, 폭이 섞인 항, 답이 하나뿐인 가장 큰 값·작은 값.
class E #(int M = 0);
  rand bit [7:0] u[8]; rand int a[8]; rand longint l[6]; rand byte b0; rand shortint s0; int t; longint lt;
  constraint r { foreach (a[i]) a[i] inside {[-9:20]}; foreach (l[i]) l[i] inside {[-64'sd5000000000:64'sd5000000000]}; }
  constraint e {
    if (M == 0) a[0] - a[1] + a[2] - a[3] == t;
    if (M == 1) a[0] - a[1] + a[2] == t;
    if (M == 2) u[0] - u[1] + u[2] - u[3] + u[4] - u[5] + u[6] - u[7] == 8'(t);
    if (M == 3) u[0] - u[1] + u[2] - u[3] + u[4] - u[5] + u[6] - u[7] == t;
    if (M == 4) a[0] - a[1] + a[2] - a[0] + a[3] - a[2] + a[4] - a[5] == t;
    if (M == 5) a[0] + a[1] + a[0] - a[2] - a[3] - a[2] + a[4] - a[5] == t;
    if (M == 6) - a[0] - a[1] - a[2] - a[3] - a[4] - a[5] - a[6] - a[7] == t;
    if (M == 7) a[0] - (a[1] - (a[2] - (a[3] - (a[4] - (a[5] - (a[6] - a[7])))))) == t;
    if (M == 8) l[0] - l[1] + l[2] - l[3] + l[4] - l[5] == lt;
    if (M == 9) a[0] - b0 + s0 - u[0] + a[1] - u[1] - 8'd200 - 8'd100 == t;
    if (M == 10) a[0] - a[1] + a[2] - a[3] + a[4] - a[5] + a[6] - a[7] == t;
  }
  function longint val();
    case (M)
      0: return a[0] - a[1] + a[2] - a[3];
      1: return a[0] - a[1] + a[2];
      2: begin bit [7:0] v = u[0] - u[1] + u[2] - u[3] + u[4] - u[5] + u[6] - u[7]; return v; end
      3: return int'(u[0]) - u[1] + u[2] - u[3] + u[4] - u[5] + u[6] - u[7];
      4: return a[3] - a[1] + a[4] - a[5];
      5: return 2 * a[0] + a[1] - 2 * a[2] - a[3] + a[4] - a[5];
      6: return -(a[0] + a[1] + a[2] + a[3] + a[4] + a[5] + a[6] + a[7]);
      7, 10: return a[0] - a[1] + a[2] - a[3] + a[4] - a[5] + a[6] - a[7];
      8: return l[0] - l[1] + l[2] - l[3] + l[4] - l[5];
      default: return int'(a[0] - b0 + s0 - u[0] + a[1] - u[1] - 8'd200 - 8'd100);   // u가 부호 없는 항이라 식 전체가 부호 없는 32비트다: b0, s0은 0으로 늘어난다(11.8.1)
    endcase
  endfunction
  function int ok();
    foreach (a[i]) if (a[i] < -9 || a[i] > 20) return 0;
    foreach (l[i]) if (l[i] < -64'sd5000000000 || l[i] > 64'sd5000000000) return 0;
    return M == 8 ? val() == lt : M == 2 ? val() == (t & 255) : val() == t;
  endfunction
endclass
module top;
  E #(0) e0 = new; E #(1) e1 = new; E #(2) e2 = new; E #(3) e3 = new; E #(4) e4 = new; E #(5) e5 = new; E #(6) e6 = new; E #(7) e7 = new; E #(8) e8 = new; E #(9) e9 = new; E #(10) e10 = new;
  int bad, tg[4]; longint ltg[3];
  initial begin
    bad = 0; tg = '{0, 58, -58, 7};
    foreach (tg[j]) begin e0.t = tg[j]; repeat (5) if (!e0.randomize() || !e0.ok()) bad++; e1.t = tg[j] / 2; repeat (5) if (!e1.randomize() || !e1.ok()) bad++; end
    $display("four terms and three terms %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{0, 255, 300, -1};
    foreach (tg[j]) begin e2.t = tg[j]; repeat (5) if (!e2.randomize() || !e2.ok()) bad++; end
    $display("difference that wraps at 8 bits %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{0, -1020, 1020, -513};
    foreach (tg[j]) begin e3.t = tg[j]; repeat (5) if (!e3.randomize() || !e3.ok()) bad++; end
    $display("unsigned elements with a negative result %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{0, 58, -58, 7};
    foreach (tg[j]) begin e4.t = tg[j]; repeat (5) if (!e4.randomize() || !e4.ok()) bad++; end
    $display("the same element on both sides %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{0, 107, -107, 7};   // 2*20 + 20 + 2*9 + 9 + 20 + 9 = 116
    foreach (tg[j]) begin e5.t = tg[j]; repeat (5) if (!e5.randomize() || !e5.ok()) bad++; end
    $display("an element used twice %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{0, 72, -160, -33};
    foreach (tg[j]) begin e6.t = tg[j]; repeat (5) if (!e6.randomize() || !e6.ok()) bad++; end
    $display("every term subtracted %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{0, 116, -116, 7};
    foreach (tg[j]) begin e7.t = tg[j]; repeat (5) if (!e7.randomize() || !e7.ok()) bad++; end
    $display("nested parentheses %s", bad ? "FAIL" : "PASS");
    bad = 0; ltg = '{64'sd0, 64'sd30000000000, -64'sd12345678901};
    foreach (ltg[j]) begin e8.lt = ltg[j]; repeat (5) if (!e8.randomize() || !e8.ok()) bad++; end
    $display("64 bits %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{0, -300, 65000, -1000};
    foreach (tg[j]) begin e9.t = tg[j]; repeat (5) if (!e9.randomize() || !e9.ok()) bad++; end
    $display("terms of different widths %s", bad ? "FAIL" : "PASS");
    bad = 0; e10.t = 116; if (!e10.randomize() || !e10.ok()) bad++; foreach (e10.a[i]) if (e10.a[i] != (i % 2 ? -9 : 20)) bad++;
    e10.t = -116; if (!e10.randomize() || !e10.ok()) bad++; foreach (e10.a[i]) if (e10.a[i] != (i % 2 ? 20 : -9)) bad++;
    $display("largest and smallest value: one answer %s", bad ? "FAIL" : "PASS");
  end
endmodule
