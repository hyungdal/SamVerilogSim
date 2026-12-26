// 함수 인자 단계가 있는 큰 합과 다른 기능의 조합(세션 43): solve-before와 함께(인자는 모두 먼저 정한다), randc 변수, dist가 걸린 인자, soft 한계,
// 한 배열에 걸린 두 합, 겹친 함수 호출(`f(g(a[1]))`), 큐와 `randomize() with`로 더한 호출, 상속한 클래스가 더한 호출, 함수 값으로 고르는 조건.
class Sb;
  rand bit [7:0] a[512]; rand bit [1:0] k; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 8000; m == f(a[5]); k == 0 -> a[6] < 4; solve k before a; }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == 8000 && m == a[5] + 1 && (k != 0 || a[6] < 4); endfunction
endclass
class Rc;
  rand bit [7:0] a[512]; randc bit [2:0] r; rand int m;
  function int f(int x, int y); return x * 8 + y; endfunction
  constraint c { a.sum() with (int'(item)) == 8000; m == f(a[5], r); }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == 8000 && m == a[5] * 8 + r; endfunction
endclass
class Ds;
  rand bit [7:0] a[512]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 8000; a[5] dist {1 := 1, 200 := 1}; soft a[6] == 9; m == f(a[5]); }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == 8000 && m == a[5] + 1 && (a[5] == 1 || a[5] == 200) && a[6] == 9; endfunction
endclass
class Two;
  rand bit [7:0] a[256]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 4000; a.sum() with (item.index < 128 ? int'(item) : 0) == 1500; m == f(a[5]) + f(a[200]); }
  function int ok(); int s = 0, h = 0; foreach (a[i]) begin s += a[i]; if (i < 128) h += a[i]; end return s == 4000 && h == 1500 && m == a[5] + a[200] + 2; endfunction
endclass
class Nest;
  rand bit [7:0] a[512]; rand int m; rand bit sel;
  function int f(int x); return x + 1; endfunction
  function int g(int x); return x & 'hf0; endfunction
  constraint c { a.sum() with (int'(item)) == 8000; m == f(g(a[1])); sel == (f(a[2]) > 100); }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == 8000 && m == (a[1] & 'hf0) + 1 && sel == (a[2] + 1 > 100); endfunction
endclass
class Q;
  rand bit [7:0] q[$]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { q.sum() with (int'(item)) == 6000; }
  function int ok(); int s = 0; foreach (q[i]) s += q[i]; return s == 6000; endfunction
endclass
class Base;
  rand bit [7:0] a[512]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 8000; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class Der extends Base;
  constraint d { m == f(a[500]) * 2; }
endclass
module top;
  initial begin
    Sb sb; Rc rc; Ds ds; Two tw; Nest ne; Q q; Der de; int bad, seen[int], n1;
    sb = new; bad = 0; repeat (8) begin if (!sb.randomize() || !sb.ok()) bad++; seen[sb.k] = 1; end
    $display("with solve-before %s", bad == 0 && seen.num() >= 2 ? "PASS" : "FAIL");
    rc = new; bad = 0; seen.delete(); repeat (8) begin if (!rc.randomize() || !rc.ok()) bad++; seen[rc.r] = 1; end
    $display("with a randc argument %s", bad == 0 && seen.num() == 8 ? "PASS" : "FAIL");
    ds = new; bad = 0; n1 = 0; repeat (16) begin if (!ds.randomize() || !ds.ok()) bad++; if (ds.a[5] == 1) n1++; end
    $display("dist on the argument and soft %s", bad == 0 && n1 >= 2 && n1 <= 14 ? "PASS" : "FAIL");
    tw = new; bad = 0; repeat (6) if (!tw.randomize() || !tw.ok()) bad++;
    $display("two sums over one array %s", bad ? "FAIL" : "PASS");
    ne = new; bad = 0; seen.delete(); repeat (8) begin if (!ne.randomize() || !ne.ok()) bad++; seen[ne.sel] = 1; end
    $display("nested calls %s", bad == 0 && seen.num() == 2 ? "PASS" : "FAIL");
    q = new; repeat (400) q.q.push_back(0); bad = 0;
    repeat (6) begin if (!q.randomize() with { m == f(q[3]) + f(q[399]); } || !q.ok()) bad++; if (q.m != q.q[3] + q.q[399] + 2) bad++; end
    $display("queue and randomize with %s", bad ? "FAIL" : "PASS");
    de = new; bad = 0; repeat (6) begin if (!de.randomize()) bad++; if (de.sum() != 8000 || de.m != (de.a[500] + 1) * 2) bad++; end
    $display("call added by a derived class %s", bad ? "FAIL" : "PASS");
  end
endmodule
