// unique와 합, 호출 사이에 바뀌는 상태: 바뀌는 목표 합, constraint_mode로 끄고 켜는 unique와 합, rand_mode로 상태가 된 원소,
// x가 든 목표(실패하고 값이 남는다)와 회복, 바뀌는 배열 크기, randomize(목록), 같은 제약의 두 객체.
class C;
  rand bit [4:0] a[10]; int k; logic [7:0] kx;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  constraint sx { a.sum() with (int'(item)) == kx; }
  function new(); sx.constraint_mode(0); endfunction
  function int total(); int t; t = 0; foreach (a[i]) t += a[i]; return t; endfunction
  function bit distinct(); foreach (a[i]) foreach (a[j]) if (i < j && a[i] == a[j]) return 0; return 1; endfunction
endclass
class D;
  rand bit [5:0] q[]; int k;
  constraint u { unique {q}; }
  constraint s { q.sum() with (int'(item)) == k; }
  function bit ok(); int t; t = 0; foreach (q[i]) begin t += q[i]; foreach (q[j]) if (i < j && q[i] == q[j]) return 0; end return t == k; endfunction
endclass
module top;
  initial begin
    C c, e; D d; int bad; bit [4:0] keep[10];
    c = new; bad = 0;
    for (int k = 45; k <= 265; k += 20) begin c.k = k; if (!c.randomize() || c.total() != k || !c.distinct()) bad++; end   // 45 = 0+…+9, 265 = 22+…+31
    for (int k = 265; k >= 45; k -= 55) begin c.k = k; if (!c.randomize() || c.total() != k || !c.distinct()) bad++; end
    $display("moving target %s", bad ? "FAIL" : "PASS");

    bad = 0; c.k = 44;
    if (c.randomize()) bad++;
    c.u.constraint_mode(0); if (!c.randomize() || c.total() != 44) bad++;
    c.k = 5; if (!c.randomize() || c.total() != 5 || c.distinct()) bad++;
    c.u.constraint_mode(1); if (c.randomize()) bad++;
    c.s.constraint_mode(0); repeat (3) if (!c.randomize() || !c.distinct()) bad++;
    c.s.constraint_mode(1); c.k = 46; if (!c.randomize() || c.total() != 46 || !c.distinct()) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");

    bad = 0; c.k = 50;
    c.a[3] = 31; c.a[3].rand_mode(0);                                           // 상태가 된 원소: 나머지 아홉의 합은 19보다 작을 수 없다(0+…+8 = 36)
    if (c.randomize()) bad++;
    c.k = 36 + 31; if (!c.randomize() || c.total() != 67 || !c.distinct() || c.a[3] != 31) bad++;
    c.k = 150; repeat (3) if (!c.randomize() || c.total() != 150 || !c.distinct() || c.a[3] != 31) bad++;
    c.a[3] = 0; c.k = 45; if (!c.randomize() || c.total() != 45 || !c.distinct() || c.a[3] != 0) bad++;
    c.a[7] = 0; c.a[7].rand_mode(0); if (c.randomize()) bad++;                  // 상태인 두 원소가 같다
    c.a[7] = 9; if (!c.randomize() || c.total() != 45 || !c.distinct() || c.a[7] != 9) bad++;
    c.a[3].rand_mode(1); c.a[7].rand_mode(1); if (!c.randomize() || c.total() != 45 || !c.distinct()) bad++;
    $display("rand_mode %s", bad ? "FAIL" : "PASS");

    bad = 0; c.s.constraint_mode(0); c.sx.constraint_mode(1);
    c.kx = 8'd100; if (!c.randomize() || c.total() != 100 || !c.distinct()) bad++;
    foreach (keep[i]) keep[i] = c.a[i];
    c.kx = 8'b0110_x100; if (c.randomize()) bad++;
    foreach (keep[i]) if (keep[i] !== c.a[i]) bad++;
    c.kx = 8'd46; if (!c.randomize() || c.total() != 46 || !c.distinct()) bad++;
    c.sx.constraint_mode(0); c.s.constraint_mode(1);
    $display("x in the target %s", bad ? "FAIL" : "PASS");

    bad = 0; c.k = 60;
    if (!c.randomize()) bad++;
    foreach (keep[i]) keep[i] = c.a[i];
    c.k = 61; if (c.randomize(null)) bad++;                                     // 난수 변수가 없다: 제약만 검사한다
    c.k = 60; if (!c.randomize(null)) bad++;
    c.k = 0; if (!c.randomize(k) || c.k != 60) bad++;                           // 목표만 난수다: 지금 원소들의 합이 된다
    foreach (keep[i]) if (keep[i] !== c.a[i]) bad++;
    c.a[0] = c.a[1]; if (c.randomize(k)) bad++;                                 // 상태인 원소 둘이 같다
    c.a[0] = keep[0];
    e = new; e.k = 45; c.k = 265;
    repeat (2) begin
      if (!e.randomize() || e.total() != 45 || !e.distinct()) bad++;
      if (!c.randomize() || c.total() != 265 || !c.distinct()) bad++;
    end
    $display("randomize(list), two objects %s", bad ? "FAIL" : "PASS");

    d = new; bad = 0;
    for (int n = 3; n <= 12; n += 3) begin
      d.q = new[n]; d.k = n * (n - 1) / 2 + 2; if (!d.randomize() || !d.ok() || d.q.size() != n) bad++;
      d.k = n * (n - 1) / 2 - 1; if (d.randomize()) bad++;
    end
    d.q = new[8]; d.k = 300; if (!d.randomize() || !d.ok()) bad++;
    d.q = new[0]; d.k = 0; if (!d.randomize() || !d.ok()) bad++;
    d.q = new[1]; d.k = 63; if (!d.randomize() || !d.ok()) bad++;
    d.q = new[65]; d.k = 2016; if (d.randomize()) bad++;                        // 6비트에 65개
    d.q = new[64]; d.k = 2016; if (!d.randomize() || !d.ok()) bad++;
    $display("changing size %s", bad ? "FAIL" : "PASS");
  end
endmodule
