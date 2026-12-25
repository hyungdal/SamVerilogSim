// 엄격한 사슬의 자리 세기에서 호출 사이에 상태가 바뀌는 경우: 한계와 방향, 생겼다 없어지는 고정 원소(사이의 자리가 꼭 맞거나 하나 남는다), rand_mode로 끈 원소, constraint_mode, 같은 시드의 재현성.
class Ch #(int N = 400);
  rand int a[N]; int lo, hi; bit down; bit pin[N]; int pv[N];
  constraint box { foreach (a[i]) { a[i] >= lo; a[i] <= hi; } }
  constraint ord { foreach (a[i]) if (i > 0) { if (down) a[i] < a[i-1]; else a[i] > a[i-1]; } }
  constraint fixd { foreach (a[i]) if (pin[i]) a[i] == pv[i]; }
  function int bad(bit ordered = 1); int n = 0;
    foreach (a[i]) begin if (a[i] < lo || a[i] > hi) n++; if (pin[i] && a[i] != pv[i]) n++; if (ordered && i > 0 && (down ? a[i] >= a[i-1] : a[i] <= a[i-1])) n++; end
    return n; endfunction
endclass

module top;
  initial begin
    Ch #(400) c; int bad, same, t[400], unordered;
    c = new; bad = 0;
    // 한계와 방향이 호출마다 바뀐다: 넓다, 꼭 맞다, 하나 남는다, 내려간다
    c.lo = -1000000; c.hi = 1000000; if (!c.randomize()) bad++; bad += c.bad();
    c.lo = 50; c.hi = 449; if (!c.randomize()) bad++; bad += c.bad(); foreach (c.a[i]) if (c.a[i] != 50 + i) bad++;
    c.down = 1; if (!c.randomize()) bad++; bad += c.bad(); foreach (c.a[i]) if (c.a[i] != 449 - i) bad++;
    c.hi = 450; repeat (3) begin if (!c.randomize()) bad++; bad += c.bad(); end
    c.down = 0; c.lo = -32'sh8000_0000; c.hi = 32'sh7fff_ffff; if (!c.randomize()) bad++; bad += c.bad();
    $display("limits: bad=%0d", bad);

    // 고정 원소: 100번과 150번 사이에 꼭 맞는 자리, 150번과 300번 사이에 하나 남는 자리
    bad = 0; c.lo = 0; c.hi = 100000;
    c.pin[100] = 1; c.pv[100] = 5000; c.pin[150] = 1; c.pv[150] = 5050; c.pin[300] = 1; c.pv[300] = 5201;
    repeat (4) begin if (!c.randomize()) bad++; bad += c.bad(); for (int i = 100; i <= 150; i++) if (c.a[i] != 4900 + i) bad++; end
    c.pin[150] = 0; repeat (3) begin if (!c.randomize()) bad++; bad += c.bad(); end
    c.pin[0] = 1; c.pv[0] = 4900; if (!c.randomize()) bad++; bad += c.bad(); for (int i = 0; i <= 100; i++) if (c.a[i] != 4900 + i) bad++;
    foreach (c.pin[i]) c.pin[i] = 0;
    if (!c.randomize()) bad++; bad += c.bad();
    $display("pins: bad=%0d", bad);

    // rand_mode로 끈 원소는 상태다: 그 값 사이에 나머지가 들어간다
    bad = 0; c.lo = 0; c.hi = 100000;
    c.a[200] = 300; c.a[200].rand_mode(0); c.a[210] = 310; c.a[210].rand_mode(0);
    repeat (3) begin if (!c.randomize()) bad++; bad += c.bad(); for (int i = 200; i <= 210; i++) if (c.a[i] != 100 + i) bad++; end
    c.a[210] = 90000; repeat (3) begin if (!c.randomize()) bad++; bad += c.bad(); if (c.a[200] != 300 || c.a[210] != 90000) bad++; end
    c.a[200].rand_mode(1); c.a[210].rand_mode(1);
    if (!c.randomize()) bad++; bad += c.bad();
    $display("rand_mode: bad=%0d", bad);

    // 순서 제약을 껐다 켠다
    bad = 0; unordered = 0; c.lo = 0; c.hi = 399;
    c.ord.constraint_mode(0); repeat (3) begin if (!c.randomize()) bad++; bad += c.bad(0); foreach (c.a[i]) if (i > 0 && c.a[i] <= c.a[i-1]) unordered = 1; end
    c.ord.constraint_mode(1); repeat (2) begin if (!c.randomize()) bad++; bad += c.bad(); foreach (c.a[i]) if (c.a[i] != i) bad++; end
    $display("mode: bad=%0d unordered=%0d", bad, unordered);

    // 같은 시드는 같은 값을 낸다(사이에 다른 호출이 끼어도)
    bad = 0; c.lo = -70000; c.hi = 70000;
    c.srandom(77); if (!c.randomize()) bad++; bad += c.bad(); t = c.a;
    c.srandom(5); if (!c.randomize()) bad++; c.hi = 329; c.lo = -70; if (!c.randomize()) bad++; bad += c.bad(); c.lo = -70000; c.hi = 70000;
    c.srandom(77); if (!c.randomize()) bad++; bad += c.bad(); same = 1; foreach (t[i]) if (t[i] != c.a[i]) same = 0;
    $display("seed: bad=%0d same=%0d", bad, same);
  end
endmodule
