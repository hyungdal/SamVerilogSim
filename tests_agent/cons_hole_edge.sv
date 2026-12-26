// 빈 곳이 있는 값 집합의 큰 합의 경계: 가장 작은 합과 가장 큰 합(답이 하나뿐이다)과 그 안쪽 한 걸음, 값이 둘뿐인 집합(합은 격자 위에만 있다),
// 한 칸짜리 빈 곳, 음수와 양수로 갈린 집합에서 합 0, 2의 거듭제곱뿐인 집합, 항이 32개(마디 먼저 굳히기를 쓰는 가장 작은 합)와 31개, 64비트 원소.
class T #(int N = 64);   // 0 아니면 1000
  rand int a[N]; int t;
  constraint r { foreach (a[i]) a[i] inside {0, 1000}; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] != 0 && a[i] != 1000) bad++; end return bad + (s != t); endfunction
endclass
class G;   // 한 칸짜리 빈 곳
  rand bit [7:0] a[200]; int t;
  constraint r { foreach (a[i]) a[i] inside {[0:100], [102:255]}; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] == 101) bad++; end return bad + (s != t); endfunction
endclass
class S;   // 음수와 양수로 갈린 집합
  rand int a[128]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-40:-30], [30:40]}; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (!(a[i] inside {[-40:-30], [30:40]})) bad++; end return bad + (s != t); endfunction
endclass
class P;   // 2의 거듭제곱
  rand int a[128]; int t;
  constraint r { foreach (a[i]) a[i] inside {1, 2, 4, 8, 16, 32, 64, 128}; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if ($countones(a[i]) != 1 || a[i] > 128 || a[i] < 1) bad++; end return bad + (s != t); endfunction
endclass
class L;   // 64비트 원소
  rand longint a[40]; longint t;
  constraint r { foreach (a[i]) a[i] inside {-64'd5_000_000_000, 7, [64'd9_000_000_000:64'd9_000_000_003]}; }
  constraint c { a.sum() == t; }
  function int check(); longint s = 0; int bad = 0; foreach (a[i]) begin s += a[i]; if (!(a[i] inside {-64'd5_000_000_000, 7, [64'd9_000_000_000:64'd9_000_000_003]})) bad++; end return bad + (s != t); endfunction
endclass
module top;
  T #(64) t; T #(32) t32; T #(31) t31; G g; S s; P p; L l;
  initial begin
    int bad;
    t = new; bad = 0;
    t.t = 0; if (!t.randomize() || t.check()) bad++;
    t.t = 64000; if (!t.randomize() || t.check()) bad++;
    t.t = 1000; if (!t.randomize() || t.check()) bad++;
    t.t = 63000; if (!t.randomize() || t.check()) bad++;
    t.t = 32000; if (!t.randomize() || t.check()) bad++;
    $display("two values %s", bad ? "FAIL" : "PASS");
    t32 = new; t31 = new; bad = 0;
    for (int i = 0; i <= 32; i += 8) begin t32.t = i * 1000; if (!t32.randomize() || t32.check()) bad++; end
    for (int i = 0; i <= 31; i += 31) begin t31.t = i * 1000; if (!t31.randomize() || t31.check()) bad++; end
    t31.t = 17000; if (!t31.randomize() || t31.check()) bad++;
    $display("32 and 31 terms %s", bad ? "FAIL" : "PASS");

    g = new; bad = 0;
    g.t = 0; if (!g.randomize() || g.check()) bad++;
    g.t = 200 * 255; if (!g.randomize() || g.check()) bad++;
    g.t = 200 * 101; if (!g.randomize() || g.check()) bad++;       // 모두 101이면 맞는 합: 101 없이 만들어야 한다
    g.t = 200 * 255 - 1; if (!g.randomize() || g.check()) bad++;
    g.t = 1; if (!g.randomize() || g.check()) bad++;
    $display("one-wide hole %s", bad ? "FAIL" : "PASS");

    s = new; bad = 0;
    s.t = 0; if (!s.randomize() || s.check()) bad++;
    s.t = -128 * 40; if (!s.randomize() || s.check()) bad++;
    s.t = 128 * 40; if (!s.randomize() || s.check()) bad++;
    s.t = 128 * 40 - 3; if (!s.randomize() || s.check()) bad++;
    s.t = -128 * 30 + 60 + 5; if (!s.randomize() || s.check()) bad++;   // 하나만 양수
    $display("two signs %s", bad ? "FAIL" : "PASS");

    p = new; bad = 0;
    p.t = 128; if (!p.randomize() || p.check()) bad++;             // 모두 1
    p.t = 128 * 128; if (!p.randomize() || p.check()) bad++;       // 모두 128
    p.t = 129; if (!p.randomize() || p.check()) bad++;
    p.t = 4000; if (!p.randomize() || p.check()) bad++;
    p.t = 128 * 128 - 64; if (!p.randomize() || p.check()) bad++;
    $display("powers of two %s", bad ? "FAIL" : "PASS");

    l = new; bad = 0;
    l.t = 40 * 7; if (!l.randomize() || l.check()) bad++;
    l.t = -64'd5_000_000_000 * 40; if (!l.randomize() || l.check()) bad++;
    l.t = 64'd9_000_000_003 * 40; if (!l.randomize() || l.check()) bad++;
    l.t = 64'd9_000_000_000 * 20 - 64'd5_000_000_000 * 12 + 7 * 8 + 31; if (!l.randomize() || l.check()) bad++;
    $display("64-bit elements %s", bad ? "FAIL" : "PASS");
  end
endmodule
