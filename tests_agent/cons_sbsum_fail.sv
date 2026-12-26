// solve-before가 있는 큰 합의 실패와 거부(세션 40): 먼저 정한 값 때문에 합을 풀 수 없으면 실패한다는 것(순서는 해의 집합을 바꾸지 않으므로, 풀 수 있는 값이 있으면 성공해야 한다),
// 어느 값으로도 풀 수 없는 합, `randomize() with`로 더한 모순, 실패하면 값이 남는 것, 풀 수 있게 바꾸면 다시 풀리는 것, solve-before의 순환(경고하고 순서를 무시한다).
class F;
  rand bit [7:0] a[300]; rand bit [3:0] m; rand int t; int top = 76500;
  constraint c { a.sum() with (int'(item)) == t; t <= top; m != 7 -> t > 76500; m == 7 -> t == 76499; solve m before t; solve t before a; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class G;
  rand bit [7:0] a[300]; rand bit m; rand int t;
  constraint c { a.sum() with (int'(item)) == t; solve m before t; solve t before a; solve a before m; }
  constraint lim { t inside {[4000:4100]}; m -> t > 4050; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
module top;
  initial begin
    F f; G g; int bad, r, v;
    f = new; bad = 0;   // m이 7일 때만 풀린다: 순서가 있어도 m을 7로 골라야 한다
    repeat (5) if (!f.randomize() || f.m != 7 || f.t != 76499 || f.sum() != 76499) bad++;
    $display("only one head value works %s", bad ? "FAIL" : "PASS");

    bad = 0; f.top = 70000; f.a[3] = 99; v = f.t;
    r = f.randomize(); if (r != 0 || f.a[3] != 99 || f.t != v || f.m != 7) bad++;
    $display("no head value works: randomize()=%0d, values kept %s", r, bad ? "FAIL" : "PASS");
    bad = 0; f.top = 76499; r = f.randomize(); if (r != 1 || f.sum() != 76499) bad++;
    $display("solvable again %s", bad ? "FAIL" : "PASS");

    bad = 0; r = f.randomize() with { a[0] == 0; }; if (r != 0) bad++;   // 76499는 원소 하나만 254인 합이다. a[0]이 0이면 닿지 않는다
    r = f.randomize() with { a[0] == 254; }; if (r != 1 || f.a[0] != 254 || f.sum() != 76499) bad++;
    r = f.randomize() with { m == 6; }; if (r != 0) bad++;
    $display("inline contradiction %s", bad ? "FAIL" : "PASS");

    g = new; bad = 0;
    repeat (3) if (!g.randomize() || g.sum() != g.t || g.t < 4000 || g.t > 4100 || (g.m && g.t <= 4050)) bad++;
    $display("cyclic ordering is ignored %s", bad ? "FAIL" : "PASS");
  end
endmodule
