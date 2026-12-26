// 함수 인자 단계가 있는 큰 합의 기본 동작(세션 43, 18.5.12): 제약 안 함수의 인자인 원소를 먼저 정하는 단계에서도 합의 마디를 준비한다(`CS::heads`의 only).
// 원소 하나가 인자인 꼴, 멀리 떨어진 두 원소가 인자인 꼴, 원소 전부가 인자인 꼴에서 제약이 맞는지, 호출마다 값이 달라지는지, 원소가 0과 큰 값으로만 쏠리지 않는지 본다.
// 고치기 전에는 인자를 정하는 단계가 전의 방식이라 첫 꼴이 호출당 0.6초, 셋째 꼴이 호출당 2.6초 걸렸다.
class A;
  rand bit [7:0] a[1024]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 16000; m == f(a[5]); }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class B;
  rand bit [7:0] a[1024]; rand int m;
  function int f(int x, int y); return 3 * x - y; endfunction
  constraint c { a.sum() with (int'(item)) == 16000; m == f(a[3], a[1000]); }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class C;
  rand bit [7:0] a[1024]; rand int b[1024];
  function int f(int x); return x * 2; endfunction
  constraint c { a.sum() with (int'(item)) == 16000; foreach (b[i]) b[i] == f(a[i]); }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
module top;
  function automatic int spread(ref bit [7:0] a[1024]);   // 0도 아니고 200 이상도 아닌 원소의 수
    int n = 0; foreach (a[i]) if (a[i] != 0 && a[i] < 200) n++; return n;
  endfunction
  initial begin
    A x; B y; C z; int bad, diff, prev, seen[int];
    x = new; bad = 0; diff = 0; prev = -1;
    repeat (8) begin
      if (!x.randomize()) bad++; if (x.sum() != 16000) bad++; if (x.m != x.a[5] + 1) bad++;
      if (spread(x.a) < 600) bad++; if (x.a[7] != prev) diff++; prev = x.a[7]; seen[x.a[5]] = 1; end
    $display("one element is an argument %s", bad ? "FAIL" : "PASS");
    $display("values change between calls %s", diff >= 4 && seen.num() >= 5 ? "PASS" : "FAIL");

    y = new; bad = 0; seen.delete();
    repeat (8) begin
      if (!y.randomize()) bad++; if (y.sum() != 16000) bad++; if (y.m != 3 * y.a[3] - y.a[1000]) bad++;
      if (spread(y.a) < 600) bad++; seen[y.m] = 1; end
    $display("two elements are arguments %s", bad ? "FAIL" : "PASS");
    $display("the function value varies %s", seen.num() >= 6 ? "PASS" : "FAIL");

    z = new; bad = 0;
    repeat (4) begin
      if (!z.randomize()) bad++; if (z.sum() != 16000) bad++; foreach (z.b[i]) if (z.b[i] != 2 * z.a[i]) bad++;
      if (spread(z.a) < 600) bad++; end
    $display("every element is an argument %s", bad ? "FAIL" : "PASS");
  end
endmodule
