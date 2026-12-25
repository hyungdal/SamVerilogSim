// 객체 배열의 with 절 안의 함수 호출(18.5.12): 인자에 쓰인 item.v를 먼저 정하고 함수는 그 값으로 부른다.
// 인자의 변수를 모을 때도 with 절을 원소마다 묶어야 한다. 전에는 첫 호출에 제약이 실패하고, 다음 호출부터는 "지원하지 않는다"는 경고와 함께 제약을 무시했다.
// 합을 받는 난수 변수, 인자가 먼저 정해져 맞을 수 없는 합, 원소의 범위 제약과 함께, 상태만 인자인 호출, item.index가 인자인 호출을 본다.
function automatic int dbl(int x); return 2 * x; endfunction
class It; rand bit [7:0] v; endclass
class Rs;   // 합은 다른 난수 변수가 받는다
  rand It o[3]; rand int t;
  constraint c { o.sum() with (dbl(int'(item.v))) == t; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
class Od;   // dbl()의 합은 늘 짝수라 61은 안 된다
  rand It o[3];
  constraint c { o.sum() with (dbl(int'(item.v))) == 61; }
  function new; foreach (o[i]) o[i] = new; endfunction
endclass
class Rg;   // 인자의 변수를 정할 때 호출이 없는 제약(범위)은 지킨다
  rand It o[4]; rand int t;
  constraint r { foreach (o[i]) o[i].v inside {[3:9]}; }
  constraint c { o.sum() with (dbl(int'(item.v))) == t; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0, bad = 0; foreach (o[i]) begin s += o[i].v; if (o[i].v < 3 || o[i].v > 9) bad++; end return bad + (t != 2 * s); endfunction
endclass
class Sk;   // 인자가 상태뿐인 호출: 순서가 필요 없고 합을 그대로 푼다
  rand It o[4]; int k = 15, t = 400;
  constraint c { o.sum() with (int'(item.v) + dbl(k)) == t; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
class Ix;   // 인자가 item.index
  rand It o[4];
  constraint c { o.sum() with (dbl(item.index) + int'(item.v)) == 112; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
class Or;   // 순서: k가 먼저(호출의 인자), 그 뒤에 합의 원소. o[0].v는 다른 호출의 인자이기도 하지만 합이 정해질 때까지 기다려야 한다
  rand It o[4]; rand bit [3:0] k; rand int y;
  constraint c { o.sum() with (int'(item.v)) == dbl(int'(k)); }
  constraint d { y == dbl(int'(o[0].v)); }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0; foreach (o[i]) s += o[i].v; return (s != 2 * k) + (y != 2 * o[0].v); endfunction
endclass
class Ne;   // 호출의 인자 안에 with 절이 있고 그 안에 또 호출이 있다
  rand It o[3]; rand int t;
  constraint c { t == dbl(o.sum() with (dbl(int'(item.v)))); }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0; foreach (o[i]) s += o[i].v; return t != 4 * s; endfunction
endclass
module m;
  Or orr = new; Ne ne = new;
  Rs rs = new; Od od = new; Rg rg = new; Sk sk = new; Ix ix = new; int r, bad;
  initial begin
    r = rs.randomize(); $display("result variable, first: r=%0d ok=%0d", r, rs.t == 2 * rs.sum());
    bad = 0; repeat (10) begin r = rs.randomize(); if (!r || rs.t != 2 * rs.sum()) bad++; end $display("result variable, next 10: bad=%0d", bad);
    r = od.randomize(); $display("odd target, first: r=%0d", r);
    r = od.randomize(); $display("odd target, second: r=%0d", r);
    r = rg.randomize(); $display("with ranges, first: r=%0d bad=%0d", r, rg.chk());
    bad = 0; repeat (10) begin r = rg.randomize(); if (!r || rg.chk()) bad++; end $display("with ranges, next 10: bad=%0d", bad);
    r = sk.randomize(); $display("state argument, first: r=%0d sum=%0d", r, sk.sum());
    sk.k = 50; r = sk.randomize(); $display("state argument, changed: r=%0d sum=%0d", r, sk.sum());
    r = ix.randomize(); $display("index argument, first: r=%0d sum=%0d", r, ix.sum());
    r = orr.randomize(); $display("ordering, first: r=%0d bad=%0d", r, orr.chk());
    bad = 0; repeat (10) begin r = orr.randomize(); if (!r || orr.chk()) bad++; end $display("ordering, next 10: bad=%0d", bad);
    r = ne.randomize(); $display("nested calls, first: r=%0d bad=%0d", r, ne.chk());
    bad = 0; repeat (10) begin r = ne.randomize(); if (!r || ne.chk()) bad++; end $display("nested calls, next 10: bad=%0d", bad);
  end
endmodule
