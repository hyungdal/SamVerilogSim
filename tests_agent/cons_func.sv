// 제약 안의 함수 호출 (IEEE 1800-2017 18.5.12): 함수는 풀기 전에 불리고 결과는 상태다.
// 그래서 인자에 쓰인 난수 변수가 그 제약의 다른 변수보다 먼저 정해진다.
function automatic int sq(int v); return v * v; endfunction
function automatic int ones(bit [7:0] v); int n = 0; for (int i = 0; i < 8; i++) n += v[i]; return n; endfunction
function automatic int tot(bit [3:0] v[3]); return v[0] + v[1] + v[2]; endfunction
function automatic int same(int v); return v; endfunction

class Basic; rand bit [7:0] x, y, z; constraint c { x < 16; y == sq(x); z > y || z == 255; } endclass
class Chain; rand bit [3:0] a[5]; constraint c { foreach (a[i]) if (i > 0) a[i] == ones(a[i-1]) + 1; } endclass   // a[0], a[1], … 순으로 정한다
class Nest; rand bit [7:0] x, w; rand bit [3:0] k; int base = 3;
  function int m(int v); return v + base; endfunction                       // 메서드. base는 상태다
  constraint c { x inside {[1:10]}; k == $clog2(x + 1); w == m(sq(k) + x[1:0]); }   // x, 그다음 k, 그다음 w
endclass
class Size; rand bit [7:0] x; rand int q[]; constraint c { x < 40; q.size() == ones(x) + 1; foreach (q[i]) q[i] == sq(i) + x; } endclass   // 함수가 크기를 정한다
class Arr; rand bit [3:0] v[3]; rand bit [7:0] s; constraint c { s == tot(v) * 2; } endclass   // 배열 인자
class Soft; rand bit [7:0] x, y; constraint c { x < 10; soft y == sq(x); } endclass
class Cyc; randc bit [2:0] r; rand bit [7:0] y; constraint c { y == sq(r) + 1; } endclass   // randc 인자
class Inner; rand bit [3:0] p; function int twice(int v); return 2 * v; endfunction endclass
class Outer; rand Inner in = new; rand bit [7:0] t; constraint c { t == in.twice(in.p) + 1; } endclass
class Order; rand bit [1:0] x; rand bit [3:0] y; constraint c { same(x) == 2; y > x; } endclass   // x는 same(x) == 2와 무관하게 먼저 정해진다: 넷 중 셋은 실패
class Loop; rand bit x, y; constraint c { x == same(y); y == same(x); } endclass             // 순환: 경고하고 함께 정한다

module t;
  int fails = 0;
  task check(string what, bit ok); if (!ok) begin fails++; $display("FAILED: %s", what); end endtask
  initial begin
    begin Basic o = new; int seen[int]; bit ok = 1;
      repeat (300) begin ok &= o.randomize() && o.y == o.x * o.x && (o.z > o.y || o.z == 255); seen[int'(o.x)]++; end
      check("y == sq(x)", ok); check("every x appears", seen.size() == 16); end
    begin Chain o = new; bit ok = 1; int first[int];
      repeat (100) begin ok &= o.randomize(); for (int i = 1; i < 5; i++) ok &= o.a[i] == ones(o.a[i-1]) + 1; first[int'(o.a[0])]++; end
      check("chain of calls", ok); check("the head of the chain is free", first.size() >= 12); end
    begin Nest o = new; bit ok = 1;
      repeat (100) ok &= o.randomize() && o.k == $clog2(o.x + 1) && o.w == o.k * o.k + o.x[1:0] + 3;
      o.base = 7; repeat (20) ok &= o.randomize() && o.w == o.k * o.k + o.x[1:0] + 7;
      check("nested calls and a method", ok); end
    begin Size o = new; bit ok = 1; int sizes[int];
      repeat (100) begin ok &= o.randomize() && o.q.size() == ones(o.x) + 1; foreach (o.q[i]) ok &= o.q[i] == i * i + o.x; sizes[o.q.size()]++; end
      check("size from a function", ok); check("several sizes", sizes.size() >= 4); end
    begin Arr o = new; bit ok = 1;
      repeat (50) ok &= o.randomize() && o.s == (o.v[0] + o.v[1] + o.v[2]) * 2;
      check("array argument", ok); end
    begin Soft o = new; bit ok = 1;
      repeat (50) ok &= o.randomize() && o.y == o.x * o.x;
      repeat (50) ok &= o.randomize() with { y == 200; } && o.y == 200 && o.x < 10;
      check("soft with a call", ok); end
    begin Cyc o = new; bit ok = 1; int cnt[8];
      repeat (64) begin ok &= o.randomize() && o.y == o.r * o.r + 1; cnt[o.r]++; end
      foreach (cnt[i]) ok &= cnt[i] == 8;
      check("randc argument keeps its cycle", ok); end
    begin Outer o = new; bit ok = 1;
      repeat (50) ok &= o.randomize() && o.t == 2 * o.in.p + 1;
      check("method of a member object", ok); end
    begin bit [7:0] p, r; bit ok = 1;
      repeat (50) ok &= std::randomize(p, r) with { p < 20; r == sq(p) % 256; } && p < 20 && r == (p * p) % 256;
      check("std::randomize", ok); end
    begin Soft o = new; bit ok = 1; int lim = 3;   // with 절의 제약이 soft보다 앞선다
      repeat (50) ok &= o.randomize() with { y == ones(x) + lim; } && o.y == ones(o.x) + 3 && o.x < 10;
      check("randomize() with", ok); end
    begin Order o = new; int n = 0; bit ok = 1;
      repeat (60) if (o.randomize()) begin n++; ok &= o.x == 2 && o.y > 2; end
      check("a successful call satisfies the constraints", ok); check("the argument is solved first, so most calls fail", n > 4 && n < 30); end
    begin Loop o = new; bit ok = 1; int n = 0;
      repeat (30) if (o.randomize()) begin n++; ok &= o.x == o.y; end
      check("circular ordering", ok && n > 5 && n < 25); end
    $display("fails=%0d", fails);
  end
endmodule
