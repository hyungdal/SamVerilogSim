// 항이 원소의 식인 합과 다른 기능의 조합(세션 45): 자리 조건이 붙은 식(`item.index < 60 ? item - 1 : 0`), 자리마다 다른 상수(`item - item.index`),
// 같은 배열의 다른 합, 열린 합(`<`, 난수 변수와 견주기), solve-before, 원소 사이의 제약, 객체 배열의 멤버(`item.v - 1`), `randomize() with`, 인라인 제약의 state 값.
class Half;
  rand int b[120];
  constraint c { foreach (b[i]) b[i] inside {[-5:30]}; b.sum() with (item.index < 60 ? item - 1 : 0) == 400; b.sum() with (item.index >= 60 ? 2 * item + 1 : 0) == 1000; }
  function int ok(); int x = 0, y = 0; foreach (b[i]) begin if (b[i] < -5 || b[i] > 30) return 0; if (i < 60) x += b[i] - 1; else y += 2 * b[i] + 1; end return x == 400 && y == 1000; endfunction
endclass
class Idx;
  rand int b[100];
  constraint c { foreach (b[i]) b[i] inside {[0:200]}; b.sum() with (item - item.index) == 77; }
  function int ok(); int x = 0; foreach (b[i]) begin if (b[i] < 0 || b[i] > 200) return 0; x += b[i] - i; end return x == 77; endfunction
endclass
class Two;   // 식의 합과 그냥 합이 한 배열에 걸린다: 두 목표가 맞아야 풀린다
  rand bit [7:0] b[128]; int s, t;
  constraint c { b.sum() with (int'(item) - 2) == t; b.sum() with (int'(item)) == s; }
  function int ok(); int x = 0; foreach (b[i]) x += b[i]; return x == s && x - 256 == t; endfunction
endclass
class Open;
  rand int b[100]; rand int m;
  constraint c { foreach (b[i]) b[i] inside {[0:40]}; b.sum() with (item + 3) < 780; b.sum() with (3 - item) == m; m inside {[-200:-100]}; }
  function int ok(); int x = 0; foreach (b[i]) begin if (b[i] < 0 || b[i] > 40) return 0; x += b[i]; end return x + 300 < 780 && 300 - x == m && m >= -200 && m <= -100; endfunction
endclass
class Sb;
  rand int b[100]; rand bit [3:0] k;
  constraint c { foreach (b[i]) b[i] inside {[0:40]}; b.sum() with (item - 1) == 100 * k; solve k before b; }
  function int ok(); int x = 0; foreach (b[i]) begin if (b[i] < 0 || b[i] > 40) return 0; x += b[i] - 1; end return x == 100 * k; endfunction
endclass
class Ch;
  rand int b[64];
  constraint c { foreach (b[i]) { b[i] inside {[0:300]}; if (i > 0) b[i] >= b[i-1]; } b.sum() with (item - 10) == 4000; b[5] == 12; }
  function int ok(); int x = 0; foreach (b[i]) begin if (b[i] < 0 || b[i] > 300 || (i > 0 && b[i] < b[i-1])) return 0; x += b[i] - 10; end return x == 4000 && b[5] == 12; endfunction
endclass
class It; rand bit [5:0] v; endclass
class Obj;
  rand It o[40];
  function new(); foreach (o[i]) o[i] = new; endfunction
  constraint c { o.sum() with (int'(item.v) - 1) == 900; }
  function int ok(); int x = 0; foreach (o[i]) x += o[i].v - 1; return x == 900; endfunction
endclass
class Plain; rand int b[100]; constraint r { foreach (b[i]) b[i] inside {[-9:20]}; } endclass
module top;
  Half h = new; Idx ix = new; Two tw = new; Open op = new; Sb sb = new; Ch ch = new; Obj ob = new; Plain p = new; int bad, k, s, seen[int];
  initial begin
    bad = 0; repeat (3) if (!h.randomize() || !h.ok()) bad++;
    $display("expression under an index condition %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (3) if (!ix.randomize() || !ix.ok()) bad++;
    $display("constant that differs per element %s", bad ? "FAIL" : "PASS");
    bad = 0; tw.s = 9000; tw.t = 9000 - 256; repeat (3) if (!tw.randomize() || !tw.ok()) bad++;
    tw.t = 9000 - 255; if (tw.randomize()) bad++;
    $display("with a plain sum of the same array %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (4) if (!op.randomize() || !op.ok()) bad++;
    $display("open sums %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (12) begin if (!sb.randomize() || !sb.ok()) bad++; seen[sb.k] = 1; end
    if (seen.size() < 5) bad++;   // k는 0~15에서 먼저 고른다: 열두 번에 다섯 가지는 나온다
    $display("solve before %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (3) if (!ch.randomize() || !ch.ok()) bad++;
    $display("ordered elements %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (3) if (!ob.randomize() || !ob.ok()) bad++;
    $display("member of an object element %s", bad ? "FAIL" : "PASS");
    bad = 0;
    for (k = 1; k <= 3; k++) begin
      if (!p.randomize() with { b.sum() with (item * k - k) == 100 * k; }) bad++;
      s = 0; foreach (p.b[i]) begin s += p.b[i] * k - k; if (p.b[i] < -9 || p.b[i] > 20) bad++; end
      if (s != 100 * k) bad++;
    end
    $display("randomize with and a state coefficient %s", bad ? "FAIL" : "PASS");
  end
endmodule
