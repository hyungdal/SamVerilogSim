// 큰 배열의 sum() 제약에서 호출 사이에 바뀌는 상태: 목표 합, 배열 크기, constraint_mode, 원소의 rand_mode(꺼진 원소는 상태 값으로 합에 들어간다).
class Cell; rand byte unsigned v; endclass

class St;
  rand byte unsigned a[];
  rand Cell c[];
  int n, k, lim;
  constraint sz { a.size() == n; }
  constraint sum { a.sum() with (int'(item)) == k; }
  constraint cap { foreach (a[i]) a[i] <= lim; }
  constraint obj { c.sum() with (int'(item.v)) == k; }
  function new(); c = new[70]; foreach (c[i]) c[i] = new; lim = 255; endfunction
  function int tot(); int s; s = 0; foreach (a[i]) s += a[i]; return s; endfunction
  function int ctot(); int s; s = 0; foreach (c[i]) s += c[i].v; return s; endfunction
  function bit capped(); foreach (a[i]) if (a[i] > lim) return 0; return 1; endfunction
endclass

module top;
  initial begin
    St s; int bad;
    s = new; bad = 0;
    // 목표와 크기를 호출마다 바꾼다(줄였다 늘렸다)
    for (int r = 0; r < 12; r++) begin
      s.n = (r * 53) % 200 + 1; s.k = (r * 97) % (s.n * 20);
      if (!s.randomize() || s.a.size() != s.n || s.tot() != s.k || s.ctot() != s.k) bad++;
    end
    $display("target and size %s", bad ? "FAIL" : "PASS");

    // 원소의 위쪽 한계가 바뀐다: 한계가 낮으면 합을 고르게 나눠야 한다. 한계 * 개수보다 큰 합은 못 푼다
    bad = 0; s.n = 100; s.k = 300;
    s.lim = 3; if (!s.randomize() || s.tot() != 300 || !s.capped()) bad++;
    foreach (s.a[i]) if (s.a[i] != 3) bad++;
    s.lim = 4; if (!s.randomize() || s.tot() != 300 || !s.capped()) bad++;
    s.lim = 2; if (s.randomize()) bad++;
    if (s.tot() != 300) bad++;   // 실패하면 그대로다
    $display("cap %s", bad ? "FAIL" : "PASS");

    // 제약을 껐다 켠다
    bad = 0; s.lim = 255; s.k = 5;
    s.sum.constraint_mode(0);
    begin int seen; seen = 0; repeat (4) begin if (!s.randomize()) bad++; if (s.tot() != 5) seen++; if (s.ctot() != 5) bad++; end if (!seen) bad++; end
    s.sum.constraint_mode(1);
    repeat (2) if (!s.randomize() || s.tot() != 5) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");

    // 꺼진 원소는 상태다: 남은 원소가 나머지를 채운다. 꺼진 것만으로 합을 넘으면 실패한다
    bad = 0; s.k = 1000;
    if (!s.randomize()) bad++;
    for (int i = 0; i < 60; i++) begin s.c[i].v = 10; s.c[i].v.rand_mode(0); end   // 600은 고정, 남은 10개가 400
    repeat (3) begin
      if (!s.randomize() || s.ctot() != 1000) bad++;
      for (int i = 0; i < 60; i++) if (s.c[i].v != 10) bad++;
    end
    for (int i = 0; i < 60; i++) s.c[i].v = 17;   // 1020 > 1000
    if (s.randomize()) bad++;
    for (int i = 0; i < 60; i++) s.c[i].v.rand_mode(1);
    if (!s.randomize() || s.ctot() != 1000) bad++;
    $display("rand_mode %s", bad ? "FAIL" : "PASS");
  end
endmodule
