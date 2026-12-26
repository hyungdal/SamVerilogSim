// 항이 원소의 식인 큰 합의 기본 동작(세션 45): `sum() with (item - 1)`, `item + 1`, `3 * item`, `item * 3 - 1`, `-item`, `5 - item`을
// int 100개(-9~20)에 걸고 목표를 바꿔 가며 푼다. 풀이기는 원소의 합과 상수로 나눠 편다(Σ(c·x + k) = c·Σx + n·k). 고치기 전에는 호출당 4~9초라 30초 안에 끝나지 않는다.
class B #(int M = 0);
  rand int b[100]; int t;
  constraint r { foreach (b[i]) b[i] inside {[-9:20]}; }
  constraint c {
    if (M == 0) b.sum() with (item - 1) == t;
    if (M == 1) b.sum() with (item + 1) == t;
    if (M == 2) b.sum() with (3 * item) == t;
    if (M == 3) b.sum() with (item * 3 - 1) == t;
    if (M == 4) b.sum() with (-item) == t;
    if (M == 5) b.sum() with (5 - item) == t;
  }
  function int f(int x);
    case (M) 0: return x - 1; 1: return x + 1; 2: return 3 * x; 3: return x * 3 - 1; 4: return -x; default: return 5 - x; endcase
  endfunction
  function int ok(); int s = 0; foreach (b[i]) begin s += f(b[i]); if (b[i] < -9 || b[i] > 20) return 0; end return s == t; endfunction
endclass
module top;
  B #(0) m0 = new; B #(1) m1 = new; B #(2) m2 = new; B #(3) m3 = new; B #(4) m4 = new; B #(5) m5 = new;
  int bad, tg[4];
  initial begin
    bad = 0; tg = '{500, -300, 0, 1234};
    foreach (tg[j]) begin m0.t = tg[j]; repeat (3) if (!m0.randomize() || !m0.ok()) bad++; end
    $display("item - 1 %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{500, -300, 0, 1234};
    foreach (tg[j]) begin m1.t = tg[j]; repeat (3) if (!m1.randomize() || !m1.ok()) bad++; end
    $display("item + 1 %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{600, -300, 0, 3333};
    foreach (tg[j]) begin m2.t = tg[j]; repeat (3) if (!m2.randomize() || !m2.ok()) bad++; end
    $display("3 * item %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{500, -400, 2, 3233};
    foreach (tg[j]) begin m3.t = tg[j]; repeat (3) if (!m3.randomize() || !m3.ok()) bad++; end
    $display("item * 3 - 1 %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{500, -300, 0, -1234};
    foreach (tg[j]) begin m4.t = tg[j]; repeat (3) if (!m4.randomize() || !m4.ok()) bad++; end
    $display("-item %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{500, -300, 0, 1234};
    foreach (tg[j]) begin m5.t = tg[j]; repeat (3) if (!m5.randomize() || !m5.ok()) bad++; end
    $display("5 - item %s", bad ? "FAIL" : "PASS");
  end
endmodule
