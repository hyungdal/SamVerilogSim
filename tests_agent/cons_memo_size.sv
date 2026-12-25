// 펼친 논리식 다시 쓰기의 경계: 호출 사이에 난수 변수의 집합이 달라진다.
// 배열이 짧아지면 이번 절이 기록보다 먼저 끝나고, 길어지면 기록이 먼저 끝난다. 0개, 1개, 큐의 넣고 빼기,
// rand_mode로 변수가 상태가 되는 경우, constraint_mode로 블록이 빠지는 경우, randomize(목록)을 본다.
class Dyn;
  rand bit [15:0] a[];
  rand bit [15:0] base;
  constraint up { foreach (a[i]) if (i > 0) a[i] > a[i-1]; }
  constraint lim { foreach (a[i]) { a[i] >= base; a[i] < base + 16'd500; } base < 16'd60000; }
  function bit ok(bit up_on = 1, bit lim_on = 1);
    foreach (a[i]) begin
      if (up_on && i > 0 && a[i] <= a[i-1]) return 0;
      if (lim_on && (a[i] < base || a[i] >= base + 500)) return 0;
    end
    return !lim_on || base < 60000;
  endfunction
endclass

class Que;
  rand bit [11:0] q[$];
  constraint c { foreach (q[i]) if (i > 0) q[i] > q[i-1]; }
  function bit ok(); foreach (q[i]) if (i > 0 && q[i] <= q[i-1]) return 0; return 1; endfunction
endclass

module top;
  initial begin
    Dyn d; Que u; int bad; int sizes[9] = '{100, 100, 100, 60, 60, 140, 0, 1, 100}; bit [15:0] b0, a5;
    d = new; bad = 0;
    foreach (sizes[k]) begin
      d.a = new[sizes[k]];
      if (!d.randomize() || !d.ok() || d.a.size() != sizes[k]) bad++;
    end
    $display("resized %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    d.a = new[220]; repeat (2) if (!d.randomize() || !d.ok()) bad++;
    d.a = new[2]; repeat (2) if (!d.randomize() || !d.ok()) bad++;
    d.a = new[100]; repeat (2) if (!d.randomize() || !d.ok()) bad++;
    $display("long, short, back %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    d.base.rand_mode(0); d.base = 1234;                          // base가 상태가 된다
    repeat (3) if (!d.randomize() || !d.ok() || d.base != 1234) bad++;
    d.base = 40000; repeat (2) if (!d.randomize() || !d.ok() || d.base != 40000) bad++;
    d.base = 60000; if (d.randomize()) bad++;
    d.base.rand_mode(1); repeat (3) if (!d.randomize() || !d.ok()) bad++;
    $display("rand_mode %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    d.up.constraint_mode(0); repeat (3) if (!d.randomize() || !d.ok(0, 1)) bad++;
    d.up.constraint_mode(1); d.lim.constraint_mode(0); repeat (3) if (!d.randomize() || !d.ok(1, 0)) bad++;
    d.lim.constraint_mode(1); repeat (3) if (!d.randomize() || !d.ok()) bad++;
    $display("constraint_mode %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    repeat (2) begin
      if (!d.randomize() || !d.ok()) bad++;
      b0 = d.base; if (!d.randomize(a) || !d.ok() || d.base != b0) bad++;            // base는 상태다
      a5 = d.a[5]; if (!d.randomize(base) || !d.ok() || d.a[5] != a5) bad++;         // a가 상태다
    end
    $display("randomize(list) %s", bad == 0 ? "PASS" : "FAIL");
    u = new; bad = 0;
    for (int n = 0; n < 130; n++) u.q.push_back(0);
    repeat (3) if (!u.randomize() || !u.ok() || u.q.size() != 130) bad++;
    repeat (30) void'(u.q.pop_front());
    repeat (3) if (!u.randomize() || !u.ok() || u.q.size() != 100) bad++;
    repeat (50) u.q.push_back(0);
    repeat (2) if (!u.randomize() || !u.ok() || u.q.size() != 150) bad++;
    u.q.delete(); if (!u.randomize() || u.q.size() != 0) bad++;
    $display("queue %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
