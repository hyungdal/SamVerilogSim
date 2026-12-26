// 함수 인자 단계가 있는 큰 합의 경계(세션 43): 합이 가장 작은 값·가장 큰 값·그 한 칸 안쪽인 경우, 항 31·32·33개(마디 먼저 굳히기는 32개부터),
// 다른 제약으로 값이 하나로 굳은 인자, 0을 걸친 부호 있는 범위, 폭에서 잘려 도는 합, 뿌리가 열린 합(`sum() == t`), 합과 무관한 변수만 인자인 경우.
class Lim #(int LO = 0, int HI = 255);
  rand bit [7:0] a[512]; rand int m; int tgt;
  function int f(int x); return x ^ 5; endfunction
  constraint c { foreach (a[i]) a[i] inside {[LO:HI]}; a.sum() with (int'(item)) == tgt; m == f(a[9]); }
  function int ok(); int s = 0; foreach (a[i]) begin s += a[i]; if (a[i] < LO || a[i] > HI) return 0; end return s == tgt && m == (a[9] ^ 5); endfunction
endclass
class N #(int K = 32);
  rand bit [7:0] a[K]; rand int m;
  function int f(int x); return x + 100; endfunction
  constraint c { a.sum() with (int'(item)) == 40 * K; m == f(a[K-1]); }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == 40 * K && m == a[K-1] + 100; endfunction
endclass
class One;
  rand bit [7:0] a[600]; rand int m;
  function int f(int x); return x * x; endfunction
  constraint c { a.sum() with (int'(item)) == 9000; a[4] == 7; m == f(a[4]); }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == 9000 && a[4] == 7 && m == 49; endfunction
endclass
class Sg;
  rand int a[200]; rand int m;
  function int f(int x); return -x; endfunction
  constraint c { foreach (a[i]) a[i] inside {[-50:50]}; a.sum() == 30; m == f(a[2]); }
  function int ok(); int s = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -50 || a[i] > 50) return 0; end return s == 30 && m == -a[2]; endfunction
endclass
class Wr;
  rand bit [7:0] a[1024]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() == 8'd77; m == f(a[0]); }
  function int ok(); bit [7:0] s = 0; foreach (a[i]) s += a[i]; return s == 77 && m == a[0] + 1; endfunction
endclass
class Op;
  rand bit [7:0] a[512]; rand int t, m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == t; t inside {[5000:6000]}; m == f(a[1]); }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == t && t >= 5000 && t <= 6000 && m == a[1] + 1; endfunction
endclass
class Un;
  rand bit [7:0] a[512]; rand bit [3:0] k; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 5000; m == f(k); }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == 5000 && m == k + 1; endfunction
endclass
module top;
  initial begin
    Lim #(0, 255) lo; Lim #(3, 250) in; N #(31) n31; N #(32) n32; N #(33) n33; One o; Sg s; Wr w; Op p; Un u; int bad, seen[int];
    lo = new; bad = 0;
    lo.tgt = 0; repeat (2) if (!lo.randomize() || !lo.ok()) bad++;
    lo.tgt = 1; repeat (2) if (!lo.randomize() || !lo.ok()) bad++;
    lo.tgt = 255 * 512; repeat (2) if (!lo.randomize() || !lo.ok()) bad++;
    lo.tgt = 255 * 512 - 1; repeat (2) if (!lo.randomize() || !lo.ok()) bad++;
    $display("smallest and largest sums %s", bad ? "FAIL" : "PASS");
    in = new; bad = 0;
    in.tgt = 3 * 512; repeat (2) if (!in.randomize() || !in.ok()) bad++;
    in.tgt = 3 * 512 + 1; repeat (2) if (!in.randomize() || !in.ok()) bad++;
    in.tgt = 250 * 512 - 1; repeat (2) if (!in.randomize() || !in.ok()) bad++;
    in.tgt = 250 * 512; repeat (2) if (!in.randomize() || !in.ok()) bad++;
    $display("range that does not start at 0 %s", bad ? "FAIL" : "PASS");
    n31 = new; n32 = new; n33 = new; bad = 0;
    repeat (6) begin if (!n31.randomize() || !n31.ok()) bad++; if (!n32.randomize() || !n32.ok()) bad++; if (!n33.randomize() || !n33.ok()) bad++; end
    $display("31, 32 and 33 terms %s", bad ? "FAIL" : "PASS");
    o = new; bad = 0; repeat (4) if (!o.randomize() || !o.ok()) bad++;
    $display("argument with a single value %s", bad ? "FAIL" : "PASS");
    s = new; bad = 0; repeat (6) begin if (!s.randomize() || !s.ok()) bad++; seen[s.a[2]] = 1; end
    $display("signed range across 0 %s", bad == 0 && seen.num() >= 4 ? "PASS" : "FAIL");
    w = new; bad = 0; repeat (4) if (!w.randomize() || !w.ok()) bad++;
    $display("sum that wraps %s", bad ? "FAIL" : "PASS");
    p = new; bad = 0; seen.delete(); repeat (6) begin if (!p.randomize() || !p.ok()) bad++; seen[p.a[1]] = 1; end
    $display("open sum value %s", bad == 0 && seen.num() >= 4 ? "PASS" : "FAIL");
    u = new; bad = 0; seen.delete(); repeat (8) begin if (!u.randomize() || !u.ok()) bad++; seen[u.k] = 1; end
    $display("argument outside the sum %s", bad == 0 && seen.num() >= 4 ? "PASS" : "FAIL");
  end
endmodule
