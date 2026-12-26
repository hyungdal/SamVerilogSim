// 한 배열에 걸린 두 합과 다른 기능의 조합: 값이 열린 합(앞쪽 합 `< k`, `inside`, `== 난수 변수`, 전체가 열린 경우), 빈 곳이 있는 값 집합(0 아니면 1000),
// 양 끝을 이은 제약과 soft와 `randomize() with`, 큐, 원소 하나의 dist, 자리가 맞지 않는 두 합(가중치가 다른 항: 전의 방식으로 풀린다), 거꾸로 쓴 조건.
class M;
  rand int a[300]; rand int y; int sel;
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint t { a.sum() == 14000; }
  constraint c0 { sel == 0 -> a.sum() with (item.index < 150 ? item : 0) < 5000; }
  constraint c1 { sel == 1 -> a.sum() with (item.index < 150 ? item : 0) inside {[9000:9100]}; }
  constraint c2 { sel == 2 -> a.sum() with (item.index < 150 ? item : 0) == y; y inside {[3000:3500]}; }
  constraint c3 { sel == 3 -> a.sum() with (item.index >= 150 ? 0 : item) == 6000; }
  function int half(); int p = 0; foreach (a[i]) if (i < 150) p += a[i]; return p; endfunction
  function int check();
    int s = 0, bad = 0, p; p = half();
    foreach (a[i]) begin s += a[i]; if (a[i] < 0 || a[i] > 100) bad++; end
    case (sel) 0: bad += !(p < 5000); 1: bad += !(p inside {[9000:9100]}); 2: bad += (p != y) + !(y inside {[3000:3500]}); 3: bad += p != 6000; endcase
    return bad + (s != 14000);
  endfunction
endclass
class O;
  rand int a[300];
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint c { a.sum() with (item.index < 150 ? item : 0) == 6000; a.sum() > 15000; }
  function int check();
    int s = 0, p = 0;
    foreach (a[i]) begin s += a[i]; if (i < 150) p += a[i]; end
    return (s <= 15000) + (p != 6000);
  endfunction
endclass
class S;
  rand int a[200];
  constraint r { foreach (a[i]) a[i] inside {0, 1000}; }
  constraint c { a.sum() with (item.index < 100 ? item : 0) == 30000; a.sum() == 90000; }
  function int check();
    int s = 0, p = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (i < 100) p += a[i]; if (a[i] != 0 && a[i] != 1000) bad++; end
    return bad + (s != 90000) + (p != 30000);
  endfunction
endclass
class X;
  rand int q[$];
  constraint r { foreach (q[i]) q[i] inside {[0:100]}; }
  constraint c { q.sum() with (item.index < 100 ? item : 0) == 4000; q.sum() == 9000; }
  constraint ends { q[0] < q[199]; soft q[5] == 77; q[150] dist {3 := 1, 96 := 1}; }
  function int check();
    int s = 0, p = 0, bad = 0;
    foreach (q[i]) begin s += q[i]; if (i < 100) p += q[i]; if (q[i] < 0 || q[i] > 100) bad++; end
    return bad + (s != 9000) + (p != 4000) + !(q[0] < q[199]) + !(q[150] inside {3, 96});
  endfunction
endclass
class U;
  rand int a[40];
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint c { a.sum() with (item.index < 20 ? 2 * item : item) == 3000; a.sum() == 2000; }
  function int check();
    int s = 0, p = 0;
    foreach (a[i]) begin s += a[i]; p += i < 20 ? 2 * a[i] : a[i]; end
    return (s != 2000) + (p != 3000);
  endfunction
endclass
module top;
  initial begin
    M m; O o; S s; X x; U u; int bad, lo, hi;
    m = new; bad = 0;
    for (int k = 0; k < 4; k++) begin m.sel = k; repeat (2) if (!m.randomize() || m.check()) bad++; end
    m.sel = 1; lo = 10000; hi = 0; repeat (6) begin void'(m.randomize()); if (m.half() < lo) lo = m.half(); if (m.half() > hi) hi = m.half(); end
    if (lo == hi) bad++;                                   // 열린 합이 늘 같은 값은 아니다
    $display("open first sum %s", bad ? "FAIL" : "PASS");
    o = new; bad = 0; repeat (3) if (!o.randomize() || o.check()) bad++;
    $display("open total %s", bad ? "FAIL" : "PASS");
    s = new; bad = 0; repeat (3) if (!s.randomize() || s.check()) bad++;
    $display("values with holes %s", bad ? "FAIL" : "PASS");
    x = new; bad = 0; repeat (200) x.q.push_back(0);
    repeat (3) if (!x.randomize() || x.check() || x.q[5] != 77) bad++;
    if (!x.randomize() with { q[5] == 12; q[100] + q[101] == 150; } || x.check() || x.q[5] != 12 || x.q[100] + x.q[101] != 150) bad++;
    $display("queue, soft, dist, with %s", bad ? "FAIL" : "PASS");
    u = new; bad = 0; repeat (2) if (!u.randomize() || u.check()) bad++;
    $display("weighted terms %s", bad ? "FAIL" : "PASS");
  end
endmodule
