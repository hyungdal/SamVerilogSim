// solve-before가 있는 큰 합의 기본 동작(세션 40): 순서가 있어도 합의 마디를 먼저 굳힌다(`CS::heads`). 먼저 정할 변수는 합의 값을 고르기 전에 정한다.
// 다른 변수 m을 원소보다 먼저(`solve m before a`), 합의 값 t를 원소보다 먼저(`solve t before a`), m을 t보다 먼저(`solve m before t`) 정하는 세 꼴에서
// 제약이 맞는지, 호출마다 값이 달라지는지, 원소가 0과 큰 값으로만 쏠리지 않는지 본다. 고치기 전에는 이 꼴이 전의 방식이라 호출당 4초쯤 걸렸다.
class A;
  rand bit [7:0] a[1024]; rand bit [1:0] m;
  constraint c { a.sum() with (int'(item)) == 16000; m == 0 -> a[0] < 5; solve m before a; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class B;
  rand bit [7:0] a[1024]; rand int t;
  constraint c { a.sum() with (int'(item)) == t; t inside {[10000:20000]}; solve t before a; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class C;
  rand bit [7:0] a[1024]; rand bit [1:0] m; rand int t;
  constraint c { a.sum() with (int'(item)) == t; t inside {[10000:20000]}; m == 0 -> t < 12000; solve m before t; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
module top;
  function automatic int spread(ref bit [7:0] a[1024]);   // 0도 아니고 200 이상도 아닌 원소의 수
    int n = 0; foreach (a[i]) if (a[i] != 0 && a[i] < 200) n++; return n;
  endfunction
  initial begin
    A x; B y; C z; int bad, seen[int], diff, prev;
    x = new; bad = 0; diff = 0; prev = -1;
    repeat (8) begin
      if (!x.randomize()) bad++; if (x.sum() != 16000) bad++; if (x.m == 0 && x.a[0] >= 5) bad++;
      if (spread(x.a) < 600) bad++; if (x.a[7] != prev) diff++; prev = x.a[7]; seen[x.m] = 1; end
    $display("variable before the elements %s", bad ? "FAIL" : "PASS");
    $display("values change between calls %s", diff >= 4 && seen.num() >= 2 ? "PASS" : "FAIL");

    y = new; bad = 0; seen.delete();
    repeat (8) begin
      if (!y.randomize()) bad++; if (y.sum() != y.t || y.t < 10000 || y.t > 20000) bad++;
      if (spread(y.a) < 500) bad++; seen[y.t] = 1; end
    $display("sum value before the elements %s", bad ? "FAIL" : "PASS");
    $display("the sum value varies %s", seen.num() >= 6 ? "PASS" : "FAIL");

    z = new; bad = 0;
    repeat (8) begin
      if (!z.randomize()) bad++; if (z.sum() != z.t || z.t < 10000 || z.t > 20000) bad++; if (z.m == 0 && z.t >= 12000) bad++;
      if (spread(z.a) < 500) bad++; end
    $display("variable before the sum value %s", bad ? "FAIL" : "PASS");
  end
endmodule
