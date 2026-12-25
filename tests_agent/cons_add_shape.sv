// 긴 덧셈의 여러 모양: 오른쪽으로 이은 것, 괄호로 둘씩 묶은 것, 뺄셈이 낀 것, 항이 곱·시프트·조건식·함수 호출인 것,
// 같은 변수가 여러 항에 나오는 것, 변수를 나눠 쓰는 두 합, 비교의 양쪽이 합인 것, 부등식.
class R;    // 오른쪽으로 이었다
  rand byte unsigned a[8];
  constraint c { (a[7] + (a[6] + (a[5] + (a[4] + (a[3] + (a[2] + (a[1] + a[0]))))))) == 900; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i]; return s == 900; endfunction
endclass
class P;    // 괄호로 묶었다
  rand byte unsigned a[8];
  constraint c { ((a[0] + a[1]) + (a[2] + a[3])) + ((a[4] + a[5]) + (a[6] + a[7])) == 77; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i]; return s == 77; endfunction
endclass
class M;    // 뺄셈이 끼어 있다: 덧셈으로만 이어진 부분만 묶인다
  rand byte unsigned a[8];
  constraint c1 { a[0] + a[1] + a[2] + a[3] - a[4] + a[5] + a[6] + a[7] == 600; }
  constraint c2 { a[0] + a[1] + a[2] + a[3] + a[5] - (a[6] + a[7] + a[4] + a[1]) == 150; }
  function bit ok(); return a[0] + a[1] + a[2] + a[3] - a[4] + a[5] + a[6] + a[7] == 600 && a[0] + a[1] + a[2] + a[3] + a[5] - (a[6] + a[7] + a[4] + a[1]) == 150; endfunction
endclass
class X;    // 항이 식이다
  rand bit [5:0] a[6]; rand bit s;
  function int twice(int v); return 2 * v; endfunction
  constraint c { a[0] * 3 + (a[1] << 2) + (s ? a[2] : 10) + (a[3] & 6'h0f) + twice(5) + a[4] % 7 + (a[5] ^ 6'd21) == 200; }
  function bit ok(); return a[0] * 3 + (a[1] << 2) + (s ? a[2] : 10) + (a[3] & 6'h0f) + 10 + a[4] % 7 + (a[5] ^ 6'd21) == 200; endfunction
endclass
class Same; // 같은 변수가 여러 항에 나온다
  rand int unsigned x, y;
  constraint c { x + x + x + x + x == 35; y + x + y + x + y == 2 * x + 3000; y < 5000; }
  function bit ok(); return x == 7 && y == 1000; endfunction
endclass
class Two;  // 두 합이 변수를 나눠 쓴다
  rand byte unsigned a[10];
  constraint c1 { a[0] + a[1] + a[2] + a[3] + a[4] + a[5] == 700; }
  constraint c2 { a[4] + a[5] + a[6] + a[7] + a[8] + a[9] == 90; }
  function bit ok(); return a[0] + a[1] + a[2] + a[3] + a[4] + a[5] == 700 && a[4] + a[5] + a[6] + a[7] + a[8] + a[9] == 90; endfunction
endclass
class Cmp;  // 양쪽이 합, 부등식
  rand byte unsigned a[10];
  constraint c1 { a[0] + a[1] + a[2] + a[3] + a[4] == a[5] + a[6] + a[7] + a[8] + a[9] + 1000; }
  constraint c2 { a[5] + a[6] + a[7] + a[8] + a[9] inside {[100:120]}; }
  function bit ok(); int l, r; l = 0; r = 0; for (int i = 0; i < 5; i++) begin l += a[i]; r += a[i + 5]; end return l == r + 1000 && r >= 100 && r <= 120; endfunction
endclass
module top;
  initial begin
    R r; P p; M m; X x; Same s; Two t; Cmp c; int bad;
    r = new; bad = 0; repeat (8) if (!r.randomize() || !r.ok()) bad++; $display("right nested %s", bad ? "FAIL" : "PASS");
    p = new; bad = 0; repeat (8) if (!p.randomize() || !p.ok()) bad++; $display("parenthesized %s", bad ? "FAIL" : "PASS");
    m = new; bad = 0; repeat (8) if (!m.randomize() || !m.ok()) bad++; $display("with minus %s", bad ? "FAIL" : "PASS");
    x = new; bad = 0; repeat (8) if (!x.randomize() || !x.ok()) bad++; $display("expression terms %s", bad ? "FAIL" : "PASS");
    s = new; bad = 0; repeat (3) if (!s.randomize() || !s.ok()) bad++; $display("same variable %s", bad ? "FAIL" : "PASS");
    t = new; bad = 0; repeat (8) if (!t.randomize() || !t.ok()) bad++; $display("two sums %s", bad ? "FAIL" : "PASS");
    c = new; bad = 0; repeat (8) if (!c.randomize() || !c.ok()) bad++; $display("sum on both sides %s", bad ? "FAIL" : "PASS");
  end
endmodule
