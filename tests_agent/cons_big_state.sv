// 큰 배열의 제약에서 호출 사이에 상태가 바뀌는 경우: 상태 변수, constraint_mode, rand_mode, 배열 크기.
// 풀이는 호출마다 지금 상태로 해야 한다. 값이 아니라 제약을 지키는지만 본다.
class C;
  rand bit [9:0] a[];
  int lo, hi;
  constraint range { foreach (a[i]) a[i] inside {[lo:hi]}; }
  constraint up { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint down { foreach (a[i]) if (i > 0) a[i] < a[i-1]; }
  function new(int n); a = new[n]; lo = 0; hi = 1023; endfunction
  function bit inRange(); foreach (a[i]) if (a[i] < lo || a[i] > hi) return 0; return 1; endfunction
  function bit isUp(); foreach (a[i]) if (i > 0 && a[i] < a[i-1]) return 0; return 1; endfunction
  function bit isDown(); foreach (a[i]) if (i > 0 && a[i] >= a[i-1]) return 0; return 1; endfunction
endclass

// 원소마다 rand_mode를 끌 수 있게 객체의 배열로 둔다
class Item; rand bit [9:0] v; endclass
class Objs;
  rand Item it[300];
  constraint up { foreach (it[i]) if (i > 0) it[i].v > it[i-1].v; }
  function new(); foreach (it[i]) begin it[i] = new; it[i].v = 2 * i; end endfunction
  function bit ok(); foreach (it[i]) if (i > 0 && it[i].v <= it[i-1].v) return 0; return 1; endfunction
endclass

module top;
  initial begin
    C c; Objs o; int bad;
    // 상태 변수로 범위를 바꾼다
    c = new(300); c.down.constraint_mode(0); bad = 0;
    repeat (2) if (!c.randomize() || !c.inRange() || !c.isUp()) bad++;
    c.lo = 500; c.hi = 520; repeat (2) if (!c.randomize() || !c.inRange() || !c.isUp()) bad++;
    c.lo = 7; c.hi = 7; if (!c.randomize() || !c.inRange() || !c.isUp() || c.a[150] != 7) bad++;
    c.lo = 9; c.hi = 8; if (c.randomize()) bad++;                 // 빈 범위
    if (c.a[150] != 7) bad++;                                     // 실패하면 값은 그대로다
    c.lo = 0; c.hi = 1023; if (!c.randomize() || !c.isUp()) bad++;
    $display("state range %s", bad == 0 ? "PASS" : "FAIL");

    // constraint_mode로 사슬의 방향을 바꾼다
    bad = 0;
    c.up.constraint_mode(0); c.down.constraint_mode(1);
    repeat (2) if (!c.randomize() || !c.isDown()) bad++;         // 300개가 엄격히 내려간다
    c.up.constraint_mode(1); if (c.randomize()) bad++;            // 둘 다 켜면 해가 없다
    c.down.constraint_mode(0); if (!c.randomize() || !c.isUp()) bad++;
    c.up.constraint_mode(0); if (!c.randomize() || !c.inRange()) bad++;   // 사슬이 없으면 원소마다 따로다
    $display("constraint_mode %s", bad == 0 ? "PASS" : "FAIL");

    // 배열 크기를 호출 사이에 바꾼다
    bad = 0; c.up.constraint_mode(1);
    c.a = new[700]; if (!c.randomize() || c.a.size() != 700 || !c.isUp()) bad++;
    c.a = new[5]; if (!c.randomize() || c.a.size() != 5 || !c.isUp()) bad++;
    c.a = new[1]; if (!c.randomize() || c.a.size() != 1) bad++;
    c.a = new[0]; if (!c.randomize() || c.a.size() != 0) bad++;
    c.a = new[400]; c.up.constraint_mode(0); c.down.constraint_mode(1);
    if (!c.randomize() || !c.isDown()) bad++;
    c.a = new[1025]; if (c.randomize()) bad++;                    // 10비트로 1025개가 엄격히 내려갈 수 없다
    c.a = new[1024]; if (!c.randomize() || !c.isDown() || c.a[0] != 1023 || c.a[1023] != 0) bad++;
    $display("resize %s", bad == 0 ? "PASS" : "FAIL");

    // rand_mode를 끈 원소는 상태다: 사슬이 그 자리에서 끊기고 양쪽은 그 값에 묶인다
    o = new; bad = 0;
    if (!o.randomize() || !o.ok()) bad++;
    o.it[100].v = 100; o.it[100].rand_mode(0); o.it[200].v = 923; o.it[200].rand_mode(0);
    repeat (3) begin
      if (!o.randomize() || !o.ok() || o.it[100].v != 100 || o.it[200].v != 923) bad++;
      if (o.it[0].v != 0 || o.it[299].v != 1022 && o.it[299].v != 1023) bad++;   // 0..100은 0..100뿐, 201..299는 924..1023 가운데 99개
    end
    o.it[200].v = 199; if (o.randomize()) bad++;                  // 100과 199 사이에 99개가 들어갈 수 없다
    o.it[200].v = 200; if (!o.randomize() || !o.ok() || o.it[150].v != 150) bad++;
    o.it[100].rand_mode(1); o.it[200].rand_mode(1);
    if (!o.randomize() || !o.ok()) bad++;
    o.it[150].rand_mode(0); o.it[150].v = 800; if (!o.randomize() || !o.ok() || o.it[150].v != 800) bad++;
    o.it[150].v = 148; if (o.randomize()) bad++;
    $display("rand_mode %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
