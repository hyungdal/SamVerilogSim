// 항이 원소의 식인 합의 경계(세션 45): 가장 작은 합·가장 큰 합과 그 한 칸 안쪽, 항 31·32·33개(마디 먼저 굳히기는 32개부터),
// 제 폭(8비트)에서 잘려 도는 식, 부호 없는 원소를 0 확장한 식, longint 식, 곱하는 수가 0·음수·2의 거듭제곱, 여러 겹의 식, 큐(크기 0과 1).
class Lim;
  rand int b[100]; int t;
  constraint c { foreach (b[i]) b[i] inside {[-9:20]}; b.sum() with (2 * item - 3) == t; }
  function int ok(); int s = 0; foreach (b[i]) begin s += 2 * b[i] - 3; if (b[i] < -9 || b[i] > 20) return 0; end return s == t; endfunction
endclass
class N #(int K = 32);
  rand int b[K];
  constraint c { foreach (b[i]) b[i] inside {[0:100]}; b.sum() with (item - 7) == 33 * K; }
  function int ok(); int s = 0; foreach (b[i]) s += b[i] - 7; return s == 33 * K; endfunction
endclass
class Wr;   // 식의 폭이 8비트다: 항도 합도 256으로 나눈 나머지다
  rand bit [7:0] b[300]; rand byte s[300];
  constraint c { b.sum() with (item + 8'd3) == 8'd77; s.sum() with (item - 8'sd5) == 8'sd100; }
  function int ok(); bit [7:0] x = 0; byte y = 0; foreach (b[i]) x += b[i] + 8'd3; foreach (s[i]) y += s[i] - 8'sd5; return x == 8'd77 && y == 8'sd100; endfunction
endclass
class Zx;   // bit [7:0] + int: 32비트로 0 확장한다
  rand bit [7:0] b[200]; int t;
  constraint c { b.sum() with (item + 1) == t; }
  function int ok(); int x = 0; foreach (b[i]) x += b[i] + 1; return x == t; endfunction
endclass
class Lg;
  rand shortint b[150]; longint t;
  constraint c { foreach (b[i]) b[i] inside {[-1000:1000]}; b.sum() with (longint'(item) * 64'd1000000000 - 64'd1) == t; }
  function int ok(); longint x = 0; foreach (b[i]) x += longint'(b[i]) * 64'd1000000000 - 64'd1; return x == t; endfunction
endclass
class Co #(int C = 0);
  rand int b[64]; int t;
  constraint c { foreach (b[i]) b[i] inside {[-20:20]}; b.sum() with (item * C + 2) == t; }
  function int ok(); int x = 0; foreach (b[i]) begin x += b[i] * C + 2; if (b[i] < -20 || b[i] > 20) return 0; end return x == t; endfunction
endclass
class Deep;
  rand int b[80]; int t;
  constraint c { foreach (b[i]) b[i] inside {[0:50]}; b.sum() with (-(3 - (item + 1) * 2) + (4 - 1)) == t; }
  function int ok(); int x = 0; foreach (b[i]) x += -(3 - (b[i] + 1) * 2) + (4 - 1); return x == t; endfunction
endclass
class Q;
  rand int q[$]; int t;
  constraint c { foreach (q[i]) q[i] inside {[0:9]}; q.sum() with (item - 1) == t; }
endclass
module top;
  Lim l = new; N #(31) n31 = new; N #(32) n32 = new; N #(33) n33 = new; Wr w = new; Zx z = new; Lg g = new;
  Co #(0) c0 = new; Co #(-2) cm = new; Co #(4) c4 = new; Deep d = new; Q q = new; int bad, tg[4];
  initial begin
    bad = 0; tg = '{-2100, -2098, 3700, 3698};   // 2 * (-900) - 300, 2 * 2000 - 300
    foreach (tg[j]) begin l.t = tg[j]; repeat (2) if (!l.randomize() || !l.ok()) bad++; end
    l.t = -2102; if (l.randomize()) bad++; l.t = 3702; if (l.randomize()) bad++; l.t = 101; if (l.randomize()) bad++;   // 범위 밖, 홀짝이 안 맞는 값
    $display("smallest and largest sums %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (3) begin if (!n31.randomize() || !n31.ok()) bad++; if (!n32.randomize() || !n32.ok()) bad++; if (!n33.randomize() || !n33.ok()) bad++; end
    $display("31, 32 and 33 terms %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (3) if (!w.randomize() || !w.ok()) bad++;
    $display("expression that wraps in 8 bits %s", bad ? "FAIL" : "PASS");
    bad = 0; tg = '{200, 201, 51200, 20000};
    foreach (tg[j]) begin z.t = tg[j]; repeat (2) if (!z.randomize() || !z.ok()) bad++; end
    z.t = 199; if (z.randomize()) bad++; z.t = 51201; if (z.randomize()) bad++;
    $display("zero-extended element %s", bad ? "FAIL" : "PASS");
    bad = 0; g.t = 64'd123000000000 - 64'd150; repeat (3) if (!g.randomize() || !g.ok()) bad++;
    g.t = -64'sd150000000000000 - 64'sd150; repeat (2) if (!g.randomize() || !g.ok()) bad++;
    g.t = 64'd123000000001; if (g.randomize()) bad++;
    $display("longint expression %s", bad ? "FAIL" : "PASS");
    bad = 0; c0.t = 128; repeat (2) if (!c0.randomize() || !c0.ok()) bad++; c0.t = 129; if (c0.randomize()) bad++;
    cm.t = 128 - 2 * 300; repeat (2) if (!cm.randomize() || !cm.ok()) bad++; cm.t = 129; if (cm.randomize()) bad++;
    c4.t = 128 + 4 * 77; repeat (2) if (!c4.randomize() || !c4.ok()) bad++; c4.t = 130; if (c4.randomize()) bad++;
    $display("coefficient 0, -2 and 4 %s", bad ? "FAIL" : "PASS");
    bad = 0; d.t = 2 * 80 + 2 * 1000; repeat (3) if (!d.randomize() || !d.ok()) bad++; d.t = 2 * 80 + 1; if (d.randomize()) bad++;
    $display("nested expression %s", bad ? "FAIL" : "PASS");
    bad = 0; q.q = {}; q.t = 0; if (!q.randomize()) bad++; q.t = 1; if (q.randomize()) bad++;
    q.q = {0}; q.t = 8; if (!q.randomize() || q.q[0] != 9) bad++; q.t = -1; if (!q.randomize() || q.q[0] != 0) bad++; q.t = 9; if (q.randomize()) bad++;
    q.q = {0, 0, 0}; q.t = 24; if (!q.randomize() || q.q[0] != 9 || q.q[1] != 9 || q.q[2] != 9) bad++;
    $display("queue of size 0, 1 and 3 %s", bad ? "FAIL" : "PASS");
  end
endmodule
