// 객체 배열의 with 절과 호출 사이의 상태: 바뀌는 목표, 새 객체로 바꾼 원소, 바뀌는 배열 크기, 켜고 끄는 rand_mode와 constraint_mode,
// 같은 클래스의 두 객체를 번갈아 푸는 경우. with 절의 item은 클래스의 제약마다 하나라서 지난 호출(다른 객체일 수도 있다)의 마지막 원소가 남는다.
// 전에는 그 남은 원소로 난수 여부를 정해서, 앞 객체의 마지막 원소가 상태면 다음 객체의 첫 호출이 틀렸다.
class It; rand bit [7:0] v; function new(int k = 0); v = k[7:0]; endfunction endclass
class C;
  rand It o[]; int t;
  constraint c { o.sum() with (int'(item.v)) == t; }
  function new(int n, int tt, int init = 0); o = new[n]; foreach (o[i]) o[i] = new(init); t = tt; endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
module m;
  C a, b; int r, bad, was; It keep;
  initial begin
    // 목표가 호출마다 바뀐다(0이 아닌 값에서 시작)
    a = new(4, 100); bad = 0;
    for (int k = 0; k < 12; k++) begin a.t = 100 + 77 * k; r = a.randomize(); if (!r || a.sum() != a.t) bad++; end
    $display("changing target: bad=%0d", bad);
    // 원소를 새 객체로 바꾼다: 마지막만, 그다음 전부
    a.t = 500; a.o[3] = new(1); r = a.randomize(); $display("last replaced: r=%0d sum=%0d", r, a.sum());
    keep = a.o[0]; was = keep.v; foreach (a.o[i]) a.o[i] = new(2); r = a.randomize(); $display("all replaced: r=%0d sum=%0d old object untouched=%0d", r, a.sum(), keep.v == was && keep != a.o[0]);
    // 배열 크기가 바뀐다
    a.o = new[6](a.o); a.o[4] = new; a.o[5] = new; a.t = 1400; r = a.randomize(); $display("grown to 6: r=%0d sum=%0d", r, a.sum());
    a.o = new[2](a.o); a.t = 300; r = a.randomize(); $display("shrunk to 2: r=%0d sum=%0d", r, a.sum());
    a.o = new[0]; a.t = 0; r = a.randomize(); $display("emptied: r=%0d", r);
    a.o = new[3]; foreach (a.o[i]) a.o[i] = new; a.t = 765; r = a.randomize(); $display("refilled: r=%0d sum=%0d", r, a.sum());
    // rand_mode를 끄고 켠다. 꺼진 원소는 손으로 준 값이 남아야 한다
    a.t = 200; a.o[2].v.rand_mode(0); a.o[2].v = 150; r = a.randomize(); $display("last off: r=%0d sum=%0d last=%0d", r, a.sum(), a.o[2].v);
    a.o[0].v.rand_mode(0); a.o[0].v = 49; r = a.randomize(); $display("first and last off: r=%0d middle=%0d", r, a.o[1].v);
    a.o[1].v.rand_mode(0); r = a.randomize(); $display("all off, matching: r=%0d", r);
    a.t = 201; r = a.randomize(); $display("all off, not matching: r=%0d", r);
    a.o[2].v.rand_mode(1); r = a.randomize(); $display("last on again: r=%0d last=%0d", r, a.o[2].v);
    foreach (a.o[i]) a.o[i].v.rand_mode(1);
    // constraint_mode
    a.t = 3; a.c.constraint_mode(0); r = a.randomize(); $display("constraint off: r=%0d", r);
    a.c.constraint_mode(1); r = a.randomize(); $display("constraint on: r=%0d sum=%0d", r, a.sum());
    // 두 객체를 번갈아. a의 마지막 원소는 상태, b는 모두 난수고 첫 호출이다
    a = new(3, 60, 20); a.o[2].v.rand_mode(0); r = a.randomize(); $display("a (last is state): r=%0d sum=%0d", r, a.sum());
    b = new(5, 999); r = b.randomize(); $display("b first after a: r=%0d sum=%0d", r, b.sum());
    bad = 0; repeat (8) begin a.t += 11; b.t -= 100; r = a.randomize(); if (!r || a.sum() != a.t || a.o[2].v != 20) bad++; r = b.randomize(); if (!r || b.sum() != b.t) bad++; end
    $display("alternating: bad=%0d", bad);
    // 반대 순서: 앞 객체는 모두 난수, 다음 객체는 마지막만 난수
    a = new(2, 300); r = a.randomize(); b = new(4, 100, 10); foreach (b.o[i]) if (i != 3) b.o[i].v.rand_mode(0);
    r = b.randomize(); $display("b (only last random) after a: r=%0d last=%0d", r, b.o[3].v);
  end
endmodule
