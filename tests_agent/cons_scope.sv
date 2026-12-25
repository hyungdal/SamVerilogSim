// 제약의 이름 찾기(IEEE 1800-2017 18.7), 객체 멤버의 제약(18.5.9), 상속(18.5.2), if-else(18.5.7), constraint_mode, rand_mode,
// randomize(목록), randomize(null), std::randomize() with (18.12.1). 출력은 난수열과 무관하다.
typedef struct packed { bit [3:0] hi; bit [3:0] lo; } pk_t;
typedef struct { rand bit [7:0] m; int keep; } up_t;
class Item;
  rand bit [7:0] v;
  rand bit [7:0] w;
  constraint cv { v inside {[10:20]}; }
endclass
class Base;
  rand bit [7:0] x, y;
  rand Item it;
  Item plain;
  rand pk_t pk;
  rand up_t up;
  rand bit [7:0] arr[4];
  bit [7:0] lim = 50;
  int sel = 0;
  static rand bit [3:0] sx;
  constraint cb { x < lim; }
  constraint cg { it.v < y; it.w == it.v + 1; }
  constraint cs { pk.hi == pk.lo + 1; up.m > 200; arr[1] == arr[0] + 1; arr[3] > arr[2]; }
  constraint ci { if (sel == 1) x == 3; else if (sel == 2) { x == 4; y == 77; } else x != 3; }
  static constraint cst { sx > 12; }
  function new(); it = new; plain = new; endfunction
  function int inner(int lim); return randomize() with { x < lim; y == local::lim; }; endfunction
endclass
class Der extends Base;
  rand bit [7:0] z;
  constraint cb { x > 100; x < 110; }     // 기반 클래스의 cb를 바꾼다
  constraint cd { z == x + y; }
endclass
module t;
  Base b = new; Der d = new; int fails = 0, x, y; bit [7:0] p, q; bit [15:0] v16; int arr[3]; bit [7:0] bq;
  task chk(string n, bit ok); if (!ok) begin fails++; $display("BAD %s", n); end endtask
  initial begin
    repeat (20) begin
      chk("r1", b.randomize());
      chk("cb", b.x < 50); chk("cg", b.it.v < b.y && b.it.w == b.it.v + 1 && b.it.v inside {[10:20]});
      chk("cs", b.pk.hi == b.pk.lo + 4'd1 && b.up.m > 200 && b.arr[1] == b.arr[0] + 8'd1 && b.arr[3] > b.arr[2]); chk("ci", b.x != 3); chk("cst", Base::sx > 12);
    end
    b.sel = 1; chk("r2", b.randomize()); chk("sel1", b.x == 3);
    b.sel = 2; chk("r3", b.randomize()); chk("sel2", b.x == 4 && b.y == 77);
    b.sel = 0;
    // with: x, y는 클래스의 것, local::x는 여기의 것
    x = 30; y = 200;
    chk("w1", b.randomize() with { x == local::x; y > 100; }); chk("w1v", b.x == 30 && b.y > 100);
    chk("w2", b.randomize() with (y) { y == x; }); chk("w2v", b.y == 30);          // 목록에 y만: x는 여기의 x(30)
    chk("w3", b.randomize() with { this.x == 9; it.v == 15; }); chk("w3v", b.x == 9 && b.it.v == 15);
    chk("w4", b.inner(40)); chk("w4v", b.x < 50 && b.y == 40);   // with 안의 lim은 클래스의 lim(50)이다(18.7). 인자 lim(40)은 local::lim
    chk("w5", !b.randomize() with { x == 60; });                                    // cb와 어긋난다
    // 꺼 둔 제약, 꺼 둔 변수
    b.cb.constraint_mode(0); chk("m1", b.randomize() with { x == 60; }); chk("m1v", b.x == 60); b.cb.constraint_mode(1);
    b.x = 49; b.x.rand_mode(0); chk("m2", b.randomize() with { y == x + 1; }); chk("m2v", b.x == 49 && b.y == 50);
    b.x = 99; chk("m3", !b.randomize()); b.x.rand_mode(1);
    // 난수가 아닌 객체 멤버는 상태다
    b.plain.v = 33; chk("p1", b.randomize() with { x == plain.v; }); chk("p1v", b.x == 33 && b.plain.v == 33);
    // 난수 객체 멤버를 끄면 그 안의 제약도 빠진다
    b.it.rand_mode(0); b.it.v = 200; b.it.w = 5; b.cg.constraint_mode(0); chk("o1", b.randomize()); chk("o1v", b.it.v == 200 && b.it.w == 5); b.it.rand_mode(1); b.cg.constraint_mode(1);
    // randomize(목록): 목록에 없는 것은 상태
    chk("l0", b.randomize() with { x == 20; }); p = b.y;
    chk("l1", b.randomize(x)); chk("l1v", b.y == p && b.x < 50);
    chk("l2", b.randomize(lim) with { lim == x + 1; }); chk("l2v", b.lim == b.x + 1);
    b.lim = 50;
    // 검사
    chk("n1", b.randomize(null)); b.x = 77; chk("n2", !b.randomize(null)); b.x = 1;
    // 상속
    repeat (10) begin chk("d1", d.randomize()); chk("d1v", d.x > 100 && d.x < 110 && d.z == 8'(d.x + d.y) && d.it.v < d.y); end
    // std::randomize with
    repeat (10) begin chk("s1", std::randomize(p, q) with { p > q; q > 250; }); chk("s1v", p > q && q > 250); end
    chk("s2", std::randomize(v16) with { v16[15:8] == 8'hab; v16[0] == 1; }); chk("s2v", v16[15:8] == 8'hab && v16[0]);
    chk("s3", std::randomize(arr) with { arr[0] + arr[1] == arr[2]; arr[2] == 10; arr[0] > 0; arr[1] > 0; }); chk("s3v", arr[0] + arr[1] == 10 && arr[0] > 0 && arr[1] > 0);
    bq = 8'h0f; chk("s4", std::randomize(bq[7:4]) with { bq[7:4] == bq[3:0] - 4'd2; }); chk("s4v", bq == 8'hdf);
    p = 5; chk("s5", std::randomize() with { p == 5; }); chk("s6", !std::randomize() with { p == 6; });
    chk("s7", !std::randomize(p) with { p > 10; p < 5; });
    $display("fails=%0d", fails);
  end
endmodule
