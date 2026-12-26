// 한 배열에 합이 둘 걸린 큰 제약의 기본 동작: 앞 절반의 합과 전체의 합(int 300개), 2의 거듭제곱 자리에서 나뉘는 바이트 1024개,
// 짝수 자리의 합과 전체의 합, 겹쳐 든 세 합(앞 100개, 앞 200개, 전체), 서로 걸친 두 창(앞 150개와 뒤 200개). 호출마다 답이 달라지는지도 본다.
class H;
  rand int a[300]; int h, t;
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint c { a.sum() with (item.index < 150 ? item : 0) == h; a.sum() == t; }
  function int check();
    int s = 0, p = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (i < 150) p += a[i]; if (a[i] < 0 || a[i] > 100) bad++; end
    return bad + (s != t) + (p != h);
  endfunction
endclass
class B;
  rand bit [7:0] a[1024];
  constraint c { a.sum() with (item.index < 512 ? int'(item) : 0) == 50000; a.sum() with (int'(item)) == 120000; }
  function int check();
    int s = 0, p = 0;
    foreach (a[i]) begin s += a[i]; if (i < 512) p += a[i]; end
    return (s != 120000) + (p != 50000);
  endfunction
endclass
class E;
  rand int a[200];
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint c { a.sum() with (item.index % 2 == 0 ? item : 0) == 4000; a.sum() == 9500; }
  function int check();
    int s = 0, p = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (i % 2 == 0) p += a[i]; if (a[i] < 0 || a[i] > 100) bad++; end
    return bad + (s != 9500) + (p != 4000);
  endfunction
endclass
class N;
  rand int a[300];
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint c { a.sum() with (item.index < 100 ? item : 0) == 4000; a.sum() with (item.index < 200 ? item : 0) == 9000; a.sum() == 14000; }
  function int check();
    int s = 0, p = 0, q = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (i < 100) p += a[i]; if (i < 200) q += a[i]; if (a[i] < 0 || a[i] > 100) bad++; end
    return bad + (s != 14000) + (p != 4000) + (q != 9000);
  endfunction
endclass
class W;
  rand int a[300];
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint c { a.sum() with (item.index < 150 ? item : 0) == 6000; a.sum() with (item.index >= 100 ? item : 0) == 9000; }
  function int check();
    int p = 0, q = 0, bad = 0;
    foreach (a[i]) begin if (i < 150) p += a[i]; if (i >= 100) q += a[i]; if (a[i] < 0 || a[i] > 100) bad++; end
    return bad + (p != 6000) + (q != 9000);
  endfunction
endclass
module top;
  initial begin
    H x; B b; E e; N n; W w; int bad, same, keep[300];
    x = new; bad = 0; same = 0; x.h = 6000; x.t = 14000;
    repeat (4) begin
      if (!x.randomize() || x.check()) bad++;
      begin int eq; eq = 0; foreach (keep[i]) begin if (keep[i] == x.a[i]) eq++; keep[i] = x.a[i]; end if (eq > 150) same++; end
    end
    x.h = 2000; x.t = 15000; if (!x.randomize() || x.check()) bad++;
    x.h = 11000; x.t = 13000; if (!x.randomize() || x.check()) bad++;
    $display("half and total %s", bad || same ? "FAIL" : "PASS");
    b = new; bad = 0; repeat (3) if (!b.randomize() || b.check()) bad++;
    $display("bytes at a power of two %s", bad ? "FAIL" : "PASS");
    e = new; bad = 0; repeat (3) if (!e.randomize() || e.check()) bad++;
    $display("even places %s", bad ? "FAIL" : "PASS");
    n = new; bad = 0; repeat (3) if (!n.randomize() || n.check()) bad++;
    $display("three nested sums %s", bad ? "FAIL" : "PASS");
    w = new; bad = 0; repeat (3) if (!w.randomize() || w.check()) bad++;
    $display("two windows %s", bad ? "FAIL" : "PASS");
  end
endmodule
