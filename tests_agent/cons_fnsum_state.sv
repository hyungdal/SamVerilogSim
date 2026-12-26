// 함수 인자 단계가 있는 큰 합과 호출 사이의 상태(세션 43): 옮겨 가는 상태 목표, 함수가 읽는 상태 변수, rand_mode(0)로 상태가 된 인자와 다시 켠 뒤,
// 함수가 든 블록의 constraint_mode, 바뀌는 배열 크기(31~34개와 700개), 번갈아 푸는 두 객체, 같은 시드의 재현성.
class A;
  rand bit [7:0] a[512]; rand int m; int tgt = 8000, off = 1;
  function int f(int x); return x + off; endfunction
  constraint c { a.sum() with (int'(item)) == tgt; }
  constraint d { m == f(a[5]); }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class D;
  rand bit [7:0] a[]; rand int m;
  function int f(int x); return x + 1; endfunction
  constraint c { a.sum() with (int'(item)) == 20 * a.size(); m == f(a[a.size() - 1]); }
  function int ok(); int s = 0; foreach (a[i]) s += a[i]; return s == 20 * a.size() && m == a[a.size() - 1] + 1; endfunction
endclass
module top;
  initial begin
    A x, y; D d; int bad, k, keep, sz[6] = '{31, 32, 33, 34, 700, 32}; bit [7:0] first[512]; int fm;
    x = new; bad = 0;
    for (k = 0; k < 6; k++) begin x.tgt = 3000 + 9000 * k; x.off = k * 7; if (!x.randomize()) bad++; if (x.sum() != x.tgt || x.m != x.a[5] + k * 7) bad++; end
    $display("moving state target and offset %s", bad ? "FAIL" : "PASS");
    x.tgt = 8000; x.off = 1; bad = 0;
    x.a[5] = 123; x.a[5].rand_mode(0); repeat (3) begin if (!x.randomize()) bad++; if (x.sum() != 8000 || x.a[5] != 123 || x.m != 124) bad++; end
    x.a[5].rand_mode(1); keep = 0; repeat (6) begin if (!x.randomize()) bad++; if (x.sum() != 8000 || x.m != x.a[5] + 1) bad++; if (x.a[5] != 123) keep++; end
    $display("rand_mode on the argument %s", bad == 0 && keep >= 4 ? "PASS" : "FAIL");
    bad = 0; x.d.constraint_mode(0); x.m = -5; x.m.rand_mode(0); repeat (3) begin if (!x.randomize()) bad++; if (x.sum() != 8000 || x.m != -5) bad++; end
    x.m.rand_mode(1); x.d.constraint_mode(1); repeat (3) begin if (!x.randomize()) bad++; if (x.sum() != 8000 || x.m != x.a[5] + 1) bad++; end
    $display("constraint_mode on the call %s", bad ? "FAIL" : "PASS");
    d = new; bad = 0; foreach (sz[i]) begin d.a = new[sz[i]]; repeat (2) if (!d.randomize() || !d.ok() || d.a.size() != sz[i]) bad++; end
    $display("changing array size %s", bad ? "FAIL" : "PASS");
    y = new; y.tgt = 20000; bad = 0;
    repeat (4) begin if (!x.randomize() || !y.randomize()) bad++; if (x.sum() != 8000 || y.sum() != 20000 || x.m != x.a[5] + 1 || y.m != y.a[5] + 1) bad++; end
    $display("two objects in turn %s", bad ? "FAIL" : "PASS");
    bad = 0; x.srandom(77); void'(x.randomize()); first = x.a; fm = x.m; void'(x.randomize());
    x.srandom(77); void'(x.randomize()); if (x.a != first || x.m != fm) bad++;
    $display("same seed gives the same values %s", bad ? "FAIL" : "PASS");
  end
endmodule
