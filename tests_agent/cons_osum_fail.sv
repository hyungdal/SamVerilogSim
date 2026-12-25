// 객체 배열의 with 절에서 실패해야 하는 경우와 그 뒤의 회복: 범위를 벗어난 합, 원소 클래스의 제약과 부딪히는 합, `randomize() with`의 모순,
// x인 목표, 상태뿐인 원소의 맞지 않는 합. 실패하면 0을 돌려주고 원소의 값은 그대로 남아야 하며, 바로 다음 호출은 다시 풀려야 한다.
// 첫 호출이 실패하는 것이 맞는 경우라서, 고친 뒤에도 "늘 성공"으로 바뀌지 않았는지를 본다.
class It; rand bit [7:0] v; constraint lim { v <= cap; } int cap = 255; function new(int k = 0); v = k[7:0]; endfunction endclass
class C;
  rand It o[4]; integer t;
  constraint c { o.sum() with (int'(item.v)) == t; }
  function new(int tt, int init = 0); foreach (o[i]) o[i] = new(init); t = tt; endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
module m;
  C c; int r;
  initial begin
    c = new(1021, 6); r = c.randomize(); $display("too large, first: r=%0d kept=%0d", r, c.sum());
    c.t = 1020; r = c.randomize(); $display("then largest: r=%0d sum=%0d", r, c.sum());
    c.t = -1; r = c.randomize(); $display("negative: r=%0d kept=%0d", r, c.sum());
    c.t = 1; r = c.randomize(); $display("then 1: r=%0d sum=%0d", r, c.sum());
    // 원소 클래스의 제약: 원소마다 9 이하면 합은 36까지
    c = new(37, 2); foreach (c.o[i]) c.o[i].cap = 9; r = c.randomize(); $display("element limit, first: r=%0d kept=%0d", r, c.sum());
    c.t = 36; r = c.randomize(); $display("element limit, at the limit: r=%0d sum=%0d", r, c.sum());
    c.o[1].cap = 100; c.t = 127; r = c.randomize(); $display("one limit raised: r=%0d sum=%0d second=%0d", r, c.sum(), c.o[1].v);
    // randomize() with의 모순
    c = new(100, 4); r = c.randomize() with { o.sum() with (int'(item.v)) == 101; }; $display("inline contradiction, first: r=%0d kept=%0d", r, c.sum());
    r = c.randomize() with { o.sum() with (item.index == 0 ? int'(item.v) : 0) == 100; }; $display("inline, first takes all: r=%0d first=%0d sum=%0d", r, c.o[0].v, c.sum());
    r = c.randomize() with { o[0].v > 100; }; $display("inline, first too large: r=%0d kept=%0d", r, c.o[0].v);
    // x인 목표
    c = new(50, 8); c.t = 'x; r = c.randomize(); $display("x target, first: r=%0d kept=%0d", r, c.sum());
    c.t = 50; r = c.randomize(); $display("then 50: r=%0d sum=%0d", r, c.sum());
    // 상태뿐인 원소
    c = new(41, 10); foreach (c.o[i]) c.o[i].v.rand_mode(0); r = c.randomize(); $display("state only, first: r=%0d kept=%0d", r, c.sum());
    c.o[0].v.rand_mode(1); r = c.randomize(); $display("one random again: r=%0d first=%0d", r, c.o[0].v);
    c.t = 29; r = c.randomize(); $display("needs a negative element: r=%0d kept=%0d", r, c.o[0].v);
  end
endmodule
