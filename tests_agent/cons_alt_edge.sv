// 두 갈래가 모두 원소의 식인 합의 경계(세션 50): 가장 큰 합·가장 작은 합(답이 하나)과 그 한 칸 안쪽, 한 갈래에 원소가 없는 조건, 갈래의 항이 31·32·33개,
// 8비트에서 잘려 도는 식, 부호 없는 원소의 음수 결과, longint 식, 곱하는 수 0, 네 겹의 조건, 크기 0·1·2·3인 큐.
class E #(int M = 0);
  rand int b[100]; int t;
  constraint r { foreach (b[i]) b[i] inside {[-9:20]}; }
  constraint c {
    if (M == 0) b.sum() with (item.index % 2 ? item : -item) == t;
    if (M == 1) b.sum() with (item.index < 200 ? -item : item) == t;          // 거짓 갈래에 원소가 없다
    if (M == 2) b.sum() with (item.index < 0 ? item : 1 - item) == t;         // 참 갈래에 원소가 없다
    if (M == 3) b.sum() with (item.index < 31 ? item : item.index < 63 ? -item : item.index < 96 ? 2 * item : 0 * item) == t;   // 31, 32, 33개와 곱하는 수 0
    if (M == 4) b.sum() with (item.index[0] ? (item.index[1] ? (item.index[2] ? (item.index[3] ? item : -item) : item + 2) : 5 - item) : -item) == t;
  }
  function int f(int x, int i);
    case (M)
      0: return i % 2 ? x : -x;
      1: return -x;
      2: return 1 - x;
      3: return i < 31 ? x : i < 63 ? -x : i < 96 ? 2 * x : 0;
      default: return i[0] ? (i[1] ? (i[2] ? (i[3] ? x : -x) : x + 2) : 5 - x) : -x;
    endcase
  endfunction
  function int ok(); int s = 0; foreach (b[i]) begin s += f(b[i], i); if (b[i] < -9 || b[i] > 20) return 0; end return s == t; endfunction
endclass
class W;   // 8비트 식: 합이 8비트에서 잘려 돈다
  rand byte b[40]; byte t;
  constraint c { b.sum() with (item.index % 2 ? item : -item) == t; }
  function int ok(); byte s = 0; foreach (b[i]) s += i % 2 ? b[i] : -b[i]; return s == t; endfunction
endclass
class U;   // 부호 없는 원소: 결과는 음수도 된다
  rand bit [7:0] u[64], v[64]; int t; longint lt;
  constraint c { u.sum() with (item.index % 2 ? int'(item) : -int'(item)) == t; v.sum() with (item.index < 32 ? longint'(item) * 3 : -longint'(item)) == lt; }
  function int ok(); int s = 0; longint l = 0; foreach (u[i]) begin s += i % 2 ? u[i] : -u[i]; l += i < 32 ? longint'(v[i]) * 3 : -longint'(v[i]); end return s == t && l == lt; endfunction
endclass
class Q;
  rand int q[$]; int t;
  constraint c { foreach (q[i]) q[i] inside {[-9:20]}; q.sum() with (item.index % 2 ? item + 1 : -item) == t; }
  function int ok(); int s = 0; foreach (q[i]) s += i % 2 ? q[i] + 1 : -q[i]; return s == t; endfunction
endclass
module top;
  E #(0) e0 = new; E #(1) e1 = new; E #(2) e2 = new; E #(3) e3 = new; E #(4) e4 = new; W w = new; U u = new; Q q = new; int bad;
  initial begin
    bad = 0; e0.t = 1450; if (!e0.randomize()) bad++; foreach (e0.b[i]) if (e0.b[i] != (i % 2 ? 20 : -9)) bad++;
    e0.t = -1450; if (!e0.randomize()) bad++; foreach (e0.b[i]) if (e0.b[i] != (i % 2 ? -9 : 20)) bad++;
    e0.t = 1449; repeat (3) if (!e0.randomize() || !e0.ok()) bad++; e0.t = -1449; repeat (3) if (!e0.randomize() || !e0.ok()) bad++;
    $display("largest and smallest sum %s", bad ? "FAIL" : "PASS");
    bad = 0; e1.t = 900; if (!e1.randomize()) bad++; foreach (e1.b[i]) if (e1.b[i] != -9) bad++; e1.t = -333; repeat (3) if (!e1.randomize() || !e1.ok()) bad++;
    e2.t = -1900; if (!e2.randomize()) bad++; foreach (e2.b[i]) if (e2.b[i] != 20) bad++; e2.t = 77; repeat (3) if (!e2.randomize() || !e2.ok()) bad++;
    $display("an empty branch %s", bad ? "FAIL" : "PASS");
    bad = 0; e3.t = 31 * 20 + 32 * 9 + 33 * 40; if (!e3.randomize() || !e3.ok()) bad++; for (int i = 0; i < 96; i++) if (e3.b[i] != (i >= 31 && i < 63 ? -9 : 20)) bad++;
    e3.t = 5; repeat (3) if (!e3.randomize() || !e3.ok()) bad++; e3.t = -800; repeat (3) if (!e3.randomize() || !e3.ok()) bad++;
    $display("31, 32 and 33 terms %s", bad ? "FAIL" : "PASS");
    bad = 0; e4.t = 123; repeat (3) if (!e4.randomize() || !e4.ok()) bad++; e4.t = -1000; repeat (3) if (!e4.randomize() || !e4.ok()) bad++;
    $display("four levels of conditions %s", bad ? "FAIL" : "PASS");
    bad = 0; w.t = 5; repeat (3) if (!w.randomize() || !w.ok()) bad++; w.t = -128; repeat (3) if (!w.randomize() || !w.ok()) bad++;
    $display("wraps in 8 bits %s", bad ? "FAIL" : "PASS");
    bad = 0; u.t = -5000; u.lt = 3000; repeat (3) if (!u.randomize() || !u.ok()) bad++; u.t = 32 * 255; u.lt = 0; repeat (3) if (!u.randomize() || !u.ok()) bad++;
    u.t = 0; u.lt = 32 * 255 * 3; if (!u.randomize() || !u.ok()) bad++; foreach (u.v[i]) if (u.v[i] != (i < 32 ? 255 : 0)) bad++;
    $display("unsigned elements and longint %s", bad ? "FAIL" : "PASS");
    bad = 0; q.t = 0; if (!q.randomize() || q.q.size() != 0) bad++;
    q.q = '{3}; q.t = -7; if (!q.randomize() || q.q[0] != 7) bad++;
    q.q = '{0, 0}; q.t = 30; if (!q.randomize() || q.q[0] != -9 || q.q[1] != 20) bad++; q.t = 4; repeat (3) if (!q.randomize() || !q.ok()) bad++;
    q.q = '{0, 0, 0}; q.t = -30; repeat (3) if (!q.randomize() || !q.ok()) bad++;
    $display("queue of size 0, 1, 2, 3 %s", bad ? "FAIL" : "PASS");
  end
endmodule
