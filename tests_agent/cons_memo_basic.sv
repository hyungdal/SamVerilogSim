// 펼친 논리식 다시 쓰기(기본): 같은 객체를 같은 상태로 거듭 난수화하면 둘째 호출부터 지난번에 편 절을 다시 쓴다.
// 호출마다 제약을 지키는지, 답이 호출마다 달라지는지, 같은 클래스의 다른 객체가 같은 기록을 써도 되는지 본다(값이 아니라 제약만 본다).
class Chain;
  rand bit [15:0] a[150];
  constraint c { foreach (a[i]) { a[i] < 16'd60000; if (i > 0) a[i] > a[i-1]; } }
  function bit ok();
    foreach (a[i]) if (a[i] >= 60000 || (i > 0 && a[i] <= a[i-1])) return 0;
    return 1;
  endfunction
endclass

// 덧셈 회로가 든 제약
class Pair;
  rand bit [15:0] a[100], b[100];
  constraint c { foreach (a[i]) { a[i] + b[i] == 16'd40000; if (i > 0) b[i] >= b[i-1]; } }
  function bit ok();
    foreach (a[i]) if (16'(a[i] + b[i]) != 40000 || (i > 0 && b[i] < b[i-1])) return 0;
    return 1;
  endfunction
endclass

// 갈라지지 않는 묶음
class Uniq;
  rand bit [5:0] a[40];
  constraint c { unique {a}; }
  function bit ok();
    bit seen[64];
    foreach (a[i]) begin if (seen[a[i]]) return 0; seen[a[i]] = 1; end
    return 1;
  endfunction
endclass

module top;
  initial begin
    Chain c1, c2; Pair p; Uniq u; int bad, diff; bit [15:0] prev, keep[150];
    c1 = new; bad = 0; diff = 0; prev = 0;
    repeat (12) begin
      if (!c1.randomize() || !c1.ok()) bad++;
      if (c1.a[75] != prev) diff++;
      prev = c1.a[75];
    end
    $display("chain %s", bad == 0 ? "PASS" : "FAIL");
    $display("chain answers differ %s", diff >= 6 ? "PASS" : "FAIL");
    // 다른 객체: 변수의 자리는 다르고 절은 같다. 먼저 풀어 둔 객체의 값은 그대로여야 한다
    c2 = new; bad = 0; keep = c1.a;
    repeat (4) if (!c2.randomize() || !c2.ok()) bad++;
    if (c1.a != keep) bad++;
    if (!c1.randomize() || !c1.ok()) bad++;
    if (!c2.ok()) bad++;
    $display("second object %s", bad == 0 ? "PASS" : "FAIL");
    p = new; bad = 0; diff = 0; prev = 0;
    repeat (8) begin
      if (!p.randomize() || !p.ok()) bad++;
      if (p.b[50] != prev) diff++;
      prev = p.b[50];
    end
    $display("pair %s", bad == 0 && diff >= 4 ? "PASS" : "FAIL");
    u = new; bad = 0; diff = 0; prev = 0;
    repeat (10) begin
      if (!u.randomize() || !u.ok()) bad++;
      if (u.a[7] != prev[5:0]) diff++;
      prev = u.a[7];
    end
    $display("unique %s", bad == 0 && diff >= 5 ? "PASS" : "FAIL");
    // 검사만 하는 호출(randomize(null))이 사이에 끼어도 된다
    bad = 0;
    repeat (3) begin
      if (!c1.randomize(null)) bad++;
      if (!c1.randomize() || !c1.ok()) bad++;
    end
    c1.a[10] = c1.a[9]; if (c1.randomize(null)) bad++;
    if (!c1.randomize() || !c1.ok()) bad++;
    $display("check-only calls %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
