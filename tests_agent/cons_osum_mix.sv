// 객체 배열의 with 절과 다른 기능의 조합(모두 첫 호출): item.index, 조건식, 두 속성, product/and/or/xor, 구조체 멤버와 담긴 객체의 속성,
// foreach와 원소 클래스의 제약, `randomize() with`, 함의, 연관 배열, 파생 클래스의 원소, 같은 배열의 두 합.
typedef struct packed { bit [3:0] a; bit [3:0] b; } pair_t;
class Sub; rand bit [5:0] u; endclass
class It;
  rand bit [7:0] v; rand bit [3:0] w; rand pair_t p; rand Sub sub;
  function new; sub = new; endfunction
endclass
class Small extends It; constraint lim { v < 50; } endclass
class Idx; rand It o[4]; constraint c { o.sum() with (item.index * int'(item.v)) == 50; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0; foreach (o[i]) s += i * o[i].v; return s; endfunction endclass
class Cnd; rand It o[6]; constraint c { o.sum() with (item.v > 100 ? 1 : 0) == 2; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0; foreach (o[i]) s += o[i].v > 100; return s; endfunction endclass
class Two; rand It o[3]; constraint c { o.sum() with (int'(item.v) + int'(item.w)) == 300; o.sum() with (int'(item.w)) == 31; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0, k = 0; foreach (o[i]) begin s += o[i].v + o[i].w; k += o[i].w; end return s * 100 + k; endfunction endclass
class Red; rand It o[3];
  constraint c { o.xor() with (item.v) == 8'h5a; o.and() with (item.w) == 4'h3; o.or() with (item.p.a) == 4'h6; o.product() with (int'(item.p.b)) == 24; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); bit [7:0] x = 0; bit [3:0] a = 4'hf, r = 0; int p = 1; foreach (o[i]) begin x ^= o[i].v; a &= o[i].w; r |= o[i].p.a; p *= o[i].p.b; end
    return (x != 8'h5a) + (a != 4'h3) + (r != 4'h6) + (p != 24); endfunction endclass
class Nest; rand It o[4]; constraint c { o.sum() with (int'(item.sub.u)) == 111; o.sum() with (int'(item.p.a) + int'(item.p.b)) == 50; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0, k = 0; foreach (o[i]) begin s += o[i].sub.u; k += o[i].p.a + o[i].p.b; end return (s != 111) + (k != 50); endfunction endclass
class Fe; rand It o[4]; constraint r { foreach (o[i]) o[i].v inside {[10:40]}; } constraint c { o.sum() with (int'(item.v)) == 100; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0, bad = 0; foreach (o[i]) begin s += o[i].v; if (o[i].v < 10 || o[i].v > 40) bad++; end return bad + (s != 100); endfunction endclass
class Der; rand It o[4]; constraint c { o.sum() with (int'(item.v)) == 150; }
  function new; foreach (o[i]) begin Small s = new; o[i] = s; end endfunction
  function int chk(); int s = 0, bad = 0; foreach (o[i]) begin s += o[i].v; if (o[i].v >= 50) bad++; end return bad + (s != 150); endfunction endclass
class Imp; rand It o[3]; rand bit on; int t = 400; constraint c { on -> o.sum() with (int'(item.v)) == t; !on -> o.sum() with (int'(item.v)) == 9; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0; foreach (o[i]) s += o[i].v; return s == (on ? 400 : 9); endfunction endclass
class As; rand It o[string]; constraint c { o.sum() with (int'(item.v)) == 444; }
  function new; o["x"] = new; o["yy"] = new; o["z"] = new; endfunction
  function int chk(); int s = 0; foreach (o[k]) s += o[k].v; return s; endfunction endclass
class Free; rand It o[4]; function new; foreach (o[i]) o[i] = new; endfunction
  function int chk(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction endclass
module m;
  Idx ix = new; Cnd cn = new; Two tw = new; Red rd = new; Nest ns = new; Fe fe = new; Der de = new; Imp im = new; As as = new; Free fr = new; int r, seen;
  initial begin
    r = ix.randomize(); $display("index: r=%0d weighted=%0d", r, ix.chk());
    r = cn.randomize(); $display("conditional: r=%0d count=%0d", r, cn.chk());
    r = tw.randomize(); $display("two properties: r=%0d chk=%0d", r, tw.chk());
    r = rd.randomize(); $display("xor/and/or/product: r=%0d bad=%0d", r, rd.chk());
    r = ns.randomize(); $display("nested: r=%0d bad=%0d", r, ns.chk());
    r = fe.randomize(); $display("foreach range: r=%0d bad=%0d", r, fe.chk());
    r = de.randomize(); $display("derived elements: r=%0d bad=%0d", r, de.chk());
    r = im.randomize() with { on == 1; }; $display("implication, on: r=%0d ok=%0d", r, im.chk() && im.on);
    r = im.randomize() with { on == 0; }; $display("implication, off: r=%0d ok=%0d", r, im.chk() && !im.on);
    seen = 0; repeat (12) begin r = im.randomize(); if (!r || !im.chk()) seen++; end $display("implication, free: bad=%0d", seen);
    r = as.randomize(); $display("associative: r=%0d sum=%0d", r, as.chk());
    r = fr.randomize() with { o.sum() with (int'(item.v)) == 33; }; $display("inline with: r=%0d sum=%0d", r, fr.chk());
    r = fr.randomize() with { o.sum() with (int'(item.v)) == 600; o.sum() with (item.index < 2 ? int'(item.v) : 0) == 120; }; $display("inline, two sums: r=%0d sum=%0d front=%0d", r, fr.chk(), fr.o[0].v + fr.o[1].v);
  end
endmodule
