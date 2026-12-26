// 함수 인자 단계가 있는 큰 합의 실패(세션 43): 풀 수 없는 합(인자를 정하는 단계에서 드러난다), 인자를 어떻게 골라도 함수 값이 제약에 맞지 않는 경우,
// 인자의 값 하나로만 풀리는 합(인자 단계가 나머지 제약을 함께 풀어 그 값을 골라야 한다), 실패한 뒤 변수의 값이 남는지, 다시 풀 수 있게 바꾼 뒤, `randomize() with`의 모순.
class A;
  rand bit [7:0] a[512]; rand int m; int tgt = 8000, lim = 1000;
  function int f(int x); return x + 500; endfunction
  constraint c { a.sum() with (int'(item)) == tgt; m == f(a[5]); m < lim; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class T;
  rand bit [7:0] a[512]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { foreach (a[i]) if (i != 5) a[i] <= 10; a[5] <= 200; a.sum() with (int'(item)) == 5110 + 200; m == f(a[5]); }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
module top;
  initial begin
    A x; T t; int bad, r; bit [7:0] old5; int oldm;
    x = new; bad = 0; repeat (3) begin if (!x.randomize()) bad++; if (x.sum() != 8000 || x.m != x.a[5] + 500) bad++; end
    $display("solvable at first %s", bad ? "FAIL" : "PASS");
    old5 = x.a[5]; oldm = x.m;
    x.tgt = 255 * 512 + 1; r = x.randomize();
    $display("sum that cannot be reached %s", r == 0 && x.a[5] == old5 && x.m == oldm ? "PASS" : "FAIL");
    x.tgt = 8000; x.lim = 400; r = x.randomize();
    $display("function value never fits %s", r == 0 && x.a[5] == old5 && x.m == oldm ? "PASS" : "FAIL");
    x.lim = 1000; bad = 0; repeat (3) begin if (!x.randomize()) bad++; if (x.sum() != 8000 || x.m != x.a[5] + 500) bad++; end
    $display("solvable again %s", bad ? "FAIL" : "PASS");
    r = x.randomize() with { a[5] == 3; m == 7; };
    $display("contradiction in randomize with %s", r == 0 ? "PASS" : "FAIL");
    t = new; bad = 0; repeat (4) begin if (!t.randomize()) bad++; if (t.sum() != 5310 || t.a[5] != 200 || t.m != 201) bad++; end
    $display("only one argument value works %s", bad ? "FAIL" : "PASS");
  end
endmodule
