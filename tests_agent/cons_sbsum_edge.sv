// solve-before가 있는 큰 합의 경계(세션 40): 먼저 정한 값이 합을 가장 작은 값이나 가장 큰 값 하나로 모는 경우, 항 31·32·33개(준비하는 한도 32의 앞뒤),
// 먼저 정할 변수가 1비트뿐인 경우와 값이 하나로 굳은 경우, 0을 걸친 부호 있는 범위, 앞쪽 변수가 합과 이어지지 않은 경우, 같은 변수를 두 번 건 solve-before.
class E;
  rand bit [7:0] a[200]; rand bit [1:0] m; rand int t;
  constraint c { a.sum() with (int'(item)) == t; m == 0 -> t == 0; m == 1 -> t == 200 * 255; m == 2 -> t == 1; m == 3 -> t == 200 * 255 - 1; solve m before t; solve m before a; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class N #(int N = 32);
  rand bit [3:0] a[N]; rand bit b; rand int t;
  constraint c { a.sum() with (int'(item)) == t; b -> t < N; !b -> t > 14 * N; solve b before t; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class S;
  rand int a[150]; rand bit [2:0] k; rand bit [3:0] free;
  constraint r { foreach (a[i]) a[i] inside {[-1000:1000]}; k inside {3}; }
  constraint c { a.sum() == 1000 * (k - 3) + 7; solve k before a; solve free before a; solve k before a; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -1000 || a[i] > 1000) bad++; end return bad + (s != 7); endfunction
endclass
module top;
  initial begin
    E e; N #(31) n31; N #(32) n32; N #(33) n33; S s; int bad, seen[int], v;
    e = new; bad = 0;
    repeat (24) begin
      if (!e.randomize()) bad++; v = e.sum(); seen[e.m] = 1;
      case (e.m) 0: if (v != 0) bad++; 1: if (v != 51000) bad++; 2: if (v != 1) bad++; 3: if (v != 50999) bad++; endcase
      if (v != e.t) bad++; end
    $display("forced ends %s", bad ? "FAIL" : "PASS");
    $display("every mode appears %s", seen.num() == 4 ? "PASS" : "FAIL");

    n31 = new; n32 = new; n33 = new; bad = 0; seen.delete();
    repeat (10) begin
      if (!n31.randomize() || n31.sum() != n31.t || (n31.b ? n31.t >= 31 : n31.t <= 14 * 31)) bad++;
      if (!n32.randomize() || n32.sum() != n32.t || (n32.b ? n32.t >= 32 : n32.t <= 14 * 32)) bad++;
      if (!n33.randomize() || n33.sum() != n33.t || (n33.b ? n33.t >= 33 : n33.t <= 14 * 33)) bad++;
      seen[n31.b] = 1; seen[2 + n32.b] = 1; seen[4 + n33.b] = 1; end
    $display("31, 32, 33 terms %s", bad ? "FAIL" : "PASS");
    $display("one-bit head takes both values %s", seen.num() == 6 ? "PASS" : "FAIL");

    s = new; bad = 0; seen.delete();
    repeat (6) begin if (!s.randomize() || s.check() || s.k != 3) bad++; seen[s.free] = 1; end
    $display("signed range, fixed head, repeated ordering %s", bad ? "FAIL" : "PASS");
    $display("unrelated head varies %s", seen.num() >= 3 ? "PASS" : "FAIL");
  end
endmodule
