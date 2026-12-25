// 객체 배열의 `sum() with (item.속성)` 경계: 원소 하나, 빈 배열, 가장 작은 합과 큰 합(해가 하나), 일부 원소만 난수인 배열(rand_mode),
// 난수 원소가 하나도 없는 배열(제약은 검사만 한다), rand가 아닌 핸들 배열, 같은 객체가 두 자리에 든 배열, 마디 먼저 굳히기를 쓰는 40개.
// 모두 객체를 만든 뒤 첫 호출의 결과를 본다. 전에는 마지막으로 본 원소 하나로 배열 전체의 난수 여부를 정했다.
class It; rand bit [7:0] v; function new(int k = 0); v = k[7:0]; endfunction endclass
class C;
  rand It o[]; int t;
  constraint c { o.sum() with (int'(item.v)) == t; }
  function new(int n, int tt, int init = 0); o = new[n]; foreach (o[i]) o[i] = new(init); t = tt; endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
class NR;   // 핸들 배열이 rand가 아니다: 원소는 상태고 z만 난수다
  It o[3]; rand bit [7:0] z;
  constraint c { o.sum() with (int'(item.v)) + z == 100; }
  function new; foreach (o[i]) o[i] = new(10 + i); endfunction
endclass
module m;
  C c; NR n = new; int r; It one;
  initial begin
    c = new(1, 200); r = c.randomize(); $display("one element: r=%0d v=%0d", r, c.o[0].v);
    c = new(0, 0); r = c.randomize(); $display("empty, target 0: r=%0d", r);
    c = new(0, 5); r = c.randomize(); $display("empty, target 5: r=%0d", r);
    c = new(4, 0, 9); r = c.randomize(); $display("smallest: r=%0d sum=%0d", r, c.sum());
    c = new(4, 1020); r = c.randomize(); $display("largest: r=%0d sum=%0d", r, c.sum());
    c = new(4, 1019); r = c.randomize(); $display("largest - 1: r=%0d sum=%0d", r, c.sum());
    c = new(4, 1021, 3); r = c.randomize(); $display("largest + 1: r=%0d sum=%0d", r, c.sum());
    // 마지막 원소만 상태
    c = new(4, 90, 5); c.o[3].v.rand_mode(0); r = c.randomize(); $display("last is state: r=%0d sum=%0d last=%0d", r, c.sum(), c.o[3].v);
    // 첫 원소만 난수
    c = new(4, 90, 20); foreach (c.o[i]) if (i) c.o[i].v.rand_mode(0); r = c.randomize(); $display("only first random: r=%0d first=%0d", r, c.o[0].v);
    // 가운데 하나만 난수
    c = new(5, 200, 30); foreach (c.o[i]) if (i != 2) c.o[i].v.rand_mode(0); r = c.randomize(); $display("only middle random: r=%0d middle=%0d", r, c.o[2].v);
    // 난수 원소가 없다
    c = new(3, 21, 7); foreach (c.o[i]) c.o[i].v.rand_mode(0); r = c.randomize(); $display("all state, matching: r=%0d", r);
    c = new(3, 22, 7); foreach (c.o[i]) c.o[i].v.rand_mode(0); r = c.randomize(); $display("all state, not matching: r=%0d", r);
    r = n.randomize(); $display("handles not rand: r=%0d z=%0d", r, n.z);
    // 같은 객체가 두 번 든다: 2 * v0 + v2
    c = new(3, 101); c.o[1] = c.o[0]; r = c.randomize(); $display("shared object: r=%0d sum=%0d odd=%0d", r, c.sum(), c.o[2].v[0]);
    c = new(2, 101); c.o[1] = c.o[0]; r = c.randomize(); $display("shared object, odd target: r=%0d", r);
    c = new(40, 3000); r = c.randomize(); $display("forty: r=%0d sum=%0d", r, c.sum());
    c = new(40, 40 * 255); r = c.randomize(); $display("forty, largest: r=%0d sum=%0d", r, c.sum());
  end
endmodule
