// 긴 덧셈 제약과 호출 사이에 바뀌는 상태: 합의 목표, 항으로 든 상태 변수, rand_mode로 상태가 된 항, constraint_mode,
// x가 든 상태 항(실패한다)과 그 뒤의 회복, randomize(목록)으로 일부만 푸는 경우.
class C;
  rand byte unsigned a[12]; int k; int off; logic [7:0] st4;
  constraint c { a[0] + a[1] + a[2] + a[3] + a[4] + a[5] + a[6] + a[7] + a[8] + a[9] + a[10] + a[11] + off + st4 == k; }
  constraint lim { foreach (a[i]) a[i] < 16; }
  function bit ok(bit sm); int s; s = off + st4; foreach (a[i]) begin s += a[i]; if (sm && a[i] >= 16) return 0; end return s == k; endfunction
endclass
class L;
  rand byte unsigned p, q, r, s, t; int k;
  constraint c { p + q + r + s + t == k; p < 200; q < 200; }
  function bit ok(); return p + q + r + s + t == k && p < 200 && q < 200; endfunction
endclass
module top;
  initial begin
    C c; L l; int bad; byte unsigned keep[12]; byte unsigned kr, ks, kt;
    c = new; c.off = 0; c.st4 = 0; bad = 0;
    // 목표가 호출마다 바뀐다
    for (int k = 0; k <= 180; k += 45) begin c.k = k; if (!c.randomize() || !c.ok(1)) bad++; end
    c.k = 181; if (c.randomize()) bad++;
    $display("target changes %s", bad ? "FAIL" : "PASS");
    // 상태 항이 바뀐다
    bad = 0; c.k = 100;
    c.off = 100; if (!c.randomize() || !c.ok(1)) bad++; foreach (c.a[i]) if (c.a[i] != 0) bad++;
    c.off = -80; if (!c.randomize() || !c.ok(1)) bad++; foreach (c.a[i]) if (c.a[i] != 15) bad++;
    c.off = 30; c.st4 = 8'd20; repeat (3) if (!c.randomize() || !c.ok(1)) bad++;
    c.off = 101; c.st4 = 0; if (c.randomize()) bad++;
    $display("state terms %s", bad ? "FAIL" : "PASS");
    // 범위 제약을 끄면 큰 합도 된다. 다시 켜면 안 된다
    bad = 0; c.off = 0; c.k = 3000;
    if (c.randomize()) bad++;
    c.lim.constraint_mode(0); repeat (2) if (!c.randomize() || !c.ok(0)) bad++;
    c.lim.constraint_mode(1); if (c.randomize()) bad++;
    c.c.constraint_mode(0); if (!c.randomize()) bad++; foreach (c.a[i]) if (c.a[i] >= 16) bad++;
    c.c.constraint_mode(1);
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");
    // 항 일부가 상태가 된다: 남은 항이 모자란 만큼을 채운다
    bad = 0; c.k = 60; if (!c.randomize() || !c.ok(1)) bad++;
    for (int i = 0; i < 8; i++) begin c.a[i] = 0; c.a[i].rand_mode(0); end
    c.k = 60; if (!c.randomize() || !c.ok(1)) bad++; for (int i = 8; i < 12; i++) if (c.a[i] != 15) bad++;
    for (int i = 0; i < 8; i++) if (c.a[i] != 0) bad++;
    c.a[0] = 15; c.k = 61; repeat (2) if (!c.randomize() || !c.ok(1) || c.a[0] != 15) bad++;
    c.k = 76; if (c.randomize()) bad++;
    c.a[0] = 200; c.k = 230; if (c.randomize()) bad++;   // 꺼 둔 변수의 값이 범위 제약을 어기면 풀 수 없다
    c.lim.constraint_mode(0); if (!c.randomize() || !c.ok(0) || c.a[0] != 200) bad++; c.lim.constraint_mode(1);
    $display("rand_mode %s", bad ? "FAIL" : "PASS");
    for (int i = 0; i < 8; i++) c.a[i].rand_mode(1);
    // x가 든 상태 항: 풀 수 없다. x가 사라지면 다시 풀린다
    bad = 0; c.k = 50; c.st4 = 8'bx; keep = c.a;
    if (c.randomize()) bad++; if (keep != c.a) bad++;
    c.st4 = 8'd5; repeat (2) if (!c.randomize() || !c.ok(1)) bad++;
    $display("x in a term %s", bad ? "FAIL" : "PASS");
    // randomize(목록): 목록에 없는 항은 그대로 둔다
    l = new; bad = 0; l.k = 500; if (!l.randomize() || !l.ok()) bad++;
    kr = l.r; ks = l.s; kt = l.t; l.k = kr + ks + kt + 150;
    repeat (3) if (!l.randomize(p, q) || !l.ok() || l.r != kr || l.s != ks || l.t != kt || l.p + l.q != 150) bad++;
    l.k = kr + ks + kt + 399; if (l.randomize(p, q)) bad++;
    if (!l.randomize(p, q, r) || !l.ok() || l.s != ks || l.t != kt) bad++;
    $display("randomize(list) %s", bad ? "FAIL" : "PASS");
  end
endmodule
