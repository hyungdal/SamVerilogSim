// solve-before가 있는 큰 합과 다른 기능의 조합(세션 40): randc 변수와 함께 쓴 순서(randc는 solve-before에 쓸 수 없다), dist가 걸린 앞쪽 변수, soft 한계, 한 배열에 걸린 두 합(앞 절반과 전체),
// 배열 전체가 앞쪽인 순서(`solve a before m`: 원소를 함께 고르는 것이라 마디 먼저 굳히기를 그대로 쓴다), 원소 하나만 앞쪽인 순서(`solve a[0] before m`),
// 이어진 순서(m before t, t before a), 큐와 `randomize() with`로 더한 순서 있는 제약, 상속한 클래스가 더한 solve-before.
class RC;
  rand bit [7:0] a[256]; randc bit [2:0] m; rand bit [1:0] n;
  constraint c { a.sum() with (int'(item)) == 4000 + 100 * m + n; n == 3 -> a[0] == 255; solve n before a; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class DS;
  rand bit [7:0] a[256]; rand bit [3:0] m; rand int t;
  constraint c { a.sum() with (int'(item)) == t; t inside {[1000:60000]}; soft t < 3000; m dist {1 := 1, 2 := 1, 9 := 0}; m == 2 -> t > 2500; m == 1 -> t < 2500; solve m before t; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class PR;
  rand bit [7:0] a[256]; rand bit [1:0] m; rand int h;
  constraint c { a.sum() with (item.index < 128 ? int'(item) : 0) == h; a.sum() with (int'(item)) == 30000; h inside {[10000:20000]}; m == 0 -> h < 12000; solve m before h; solve h before a; }
  function int sum(int lo, int hi); int s = 0; for (int i = lo; i < hi; i++) s += a[i]; return s; endfunction
endclass
class AF;
  rand bit [7:0] a[300]; rand bit m;
  constraint c { a.sum() with (int'(item)) == 9000; m == (a[0] > a[1]); solve a before m; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class EF;
  rand bit [7:0] a[300]; rand bit m;
  constraint c { a.sum() with (int'(item)) == 9000; m == (a[0] > 100); solve a[0] before m; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class Q;
  rand bit [7:0] q[$]; rand bit [1:0] m;
  constraint c { q.sum() with (int'(item)) == 5000; }
  function int sum(); int s = 0; foreach (q[i]) s += q[i]; return s; endfunction
endclass
class Base;
  rand bit [7:0] a[200]; rand int t; rand bit [1:0] m;
  constraint c { a.sum() with (int'(item)) == t; t inside {[2000:40000]}; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class Der extends Base;
  constraint d { m == 3 -> t > 39000; m != 3 -> t < 3000; solve m before t; }
endclass
module top;
  initial begin
    RC rc; DS ds; PR pr; AF af; EF ef; Q q; Der de; int bad, seen[int], hi, big;
    rc = new; bad = 0;
    repeat (2) begin seen.delete(); repeat (8) begin if (!rc.randomize() || rc.sum() != 4000 + 100 * rc.m + rc.n || (rc.n == 3 && rc.a[0] != 255)) bad++; seen[rc.m] = 1; end if (seen.num() != 8) bad++; end
    $display("randc beside an ordering cycles %s", bad ? "FAIL" : "PASS");

    ds = new; bad = 0; seen.delete(); big = 0;
    repeat (16) begin
      if (!ds.randomize() || ds.sum() != ds.t) bad++; seen[ds.m] = 1;
      if (ds.t >= 3000 || (ds.m == 2 ? ds.t <= 2500 : ds.t >= 2500)) bad++; if (ds.m != 1 && ds.m != 2) bad++; end
    $display("dist head, soft bound %s", bad ? "FAIL" : "PASS");
    $display("both dist values appear %s", seen.num() == 2 ? "PASS" : "FAIL");

    pr = new; bad = 0;
    repeat (6) begin
      if (!pr.randomize() || pr.sum(0, 128) != pr.h || pr.sum(0, 256) != 30000) bad++;
      if (pr.h < 10000 || pr.h > 20000 || (pr.m == 0 && pr.h >= 12000)) bad++; end
    $display("two sums on one array %s", bad ? "FAIL" : "PASS");

    af = new; bad = 0; seen.delete();
    repeat (12) begin if (!af.randomize() || af.sum() != 9000 || af.m != (af.a[0] > af.a[1])) bad++; seen[af.m] = 1; end
    $display("whole array first %s", bad ? "FAIL" : "PASS");
    $display("the dependent bit takes both values %s", seen.num() == 2 ? "PASS" : "FAIL");

    ef = new; bad = 0; hi = 0;   // a[0]을 먼저, 제 값 가운데서 고르게 뽑는다(0~255): 100을 넘는 값이 자주 나온다. 순서가 없으면 a[0]은 평균 30 둘레다
    repeat (20) begin if (!ef.randomize() || ef.sum() != 9000 || ef.m != (ef.a[0] > 100)) bad++; if (ef.a[0] > 100) hi++; end
    $display("one element first %s", bad ? "FAIL" : "PASS");
    $display("the first element is drawn from its own range %s", hi >= 6 && hi <= 18 ? "PASS" : "FAIL");

    q = new; repeat (200) q.q.push_back(0); bad = 0; seen.delete();
    repeat (8) begin
      if (!q.randomize() with { m < 2 -> q[0] == 0; m >= 2 -> q[0] == 200; solve m before q; }) bad++;
      if (q.sum() != 5000 || q.q.size() != 200 || q.q[0] != (q.m < 2 ? 0 : 200)) bad++; seen[q.m] = 1; end
    $display("queue with an inline ordering %s", bad ? "FAIL" : "PASS");
    $display("inline head varies %s", seen.num() >= 3 ? "PASS" : "FAIL");

    de = new; bad = 0; big = 0;
    repeat (20) begin if (!de.randomize() || de.sum() != de.t || (de.m == 3 ? de.t <= 39000 : de.t >= 3000)) bad++; if (de.m == 3) big++; end
    $display("ordering added by a derived class %s", bad ? "FAIL" : "PASS");
    $display("the rare branch follows the head %s", big >= 1 && big <= 12 ? "PASS" : "FAIL");
  end
endmodule
