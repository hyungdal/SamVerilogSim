// 조건의 두 갈래가 모두 원소의 식인 큰 합의 기본 동작(세션 50): `sum() with (item.index % 2 ? item : -item)`처럼 난수 없는 조건이 원소를 갈래로 가르고
// 갈래마다 원소의 식(더하기·빼기·상수 배)이 있는 꼴을 int 100개(-9~20)에 걸고 목표를 바꿔 가며 푼다. 풀이기는 계수가 같은 갈래의 원소를 한 덧셈 트리에 모아
// Σ 계수·뿌리 + 상수로 편다. 고치기 전에는 호출당 2~4초라 30초 안에 끝나지 않는다.
class B #(int M = 0);
  rand int b[100]; int t;
  constraint r { foreach (b[i]) b[i] inside {[-9:20]}; }
  constraint c {
    if (M == 0) b.sum() with (item.index % 2 ? item : -item) == t;
    if (M == 1) b.sum() with (item.index < 50 ? item + 1 : item - 1) == t;
    if (M == 2) b.sum() with (item.index % 3 == 0 ? item : item.index % 3 == 1 ? -item : 2 * item + 1) == t;
    if (M == 3) b.sum() with (item.index < 30 ? 3 - item : 2 * item) == t;
    if (M == 4) b.sum() with (-(item.index % 2 ? 2 * item - 1 : 4 - item)) == t;
    if (M == 5) b.sum() with ((item.index % 4 == 0 ? item : -item) + (item.index % 5 == 0 ? 7 : 0)) == t;
  }
  function int f(int x, int i);
    case (M)
      0: return i % 2 ? x : -x;
      1: return i < 50 ? x + 1 : x - 1;
      2: return i % 3 == 0 ? x : i % 3 == 1 ? -x : 2 * x + 1;
      3: return i < 30 ? 3 - x : 2 * x;
      4: return -(i % 2 ? 2 * x - 1 : 4 - x);
      default: return (i % 4 == 0 ? x : -x) + (i % 5 == 0 ? 7 : 0);
    endcase
  endfunction
  function int ok(); int s = 0; foreach (b[i]) begin s += f(b[i], i); if (b[i] < -9 || b[i] > 20) return 0; end return s == t; endfunction
endclass
module top;
  B #(0) m0 = new; B #(1) m1 = new; B #(2) m2 = new; B #(3) m3 = new; B #(4) m4 = new; B #(5) m5 = new;
  int bad, tg[4];
  initial begin
    bad = 0; tg = '{40, -700, 0, 1234};
    foreach (tg[j]) begin m0.t = tg[j]; repeat (3) if (!m0.randomize() || !m0.ok()) bad++; end
    $display("odd plus, even minus %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{500, -300, 0, 1777};
    foreach (tg[j]) begin m1.t = tg[j]; repeat (3) if (!m1.randomize() || !m1.ok()) bad++; end
    $display("item + 1 then item - 1 %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{140, -1000, 33, 2001};
    foreach (tg[j]) begin m2.t = tg[j]; repeat (3) if (!m2.randomize() || !m2.ok()) bad++; end
    $display("three branches %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{90, -1501, 7, 2900};
    foreach (tg[j]) begin m3.t = tg[j]; repeat (3) if (!m3.randomize() || !m3.ok()) bad++; end
    $display("3 - item then 2 * item %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{-150, -1500, 0, 1111};
    foreach (tg[j]) begin m4.t = tg[j]; repeat (3) if (!m4.randomize() || !m4.ok()) bad++; end
    $display("minus over both branches, one of them doubled %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{140, -1400, -3, 1200};
    foreach (tg[j]) begin m5.t = tg[j]; repeat (3) if (!m5.randomize() || !m5.ok()) bad++; end
    $display("branches plus a constant per position %s", bad ? "FAIL" : "PASS");
  end
endmodule
