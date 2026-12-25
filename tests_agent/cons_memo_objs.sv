// 펼친 논리식 다시 쓰기: 같은 제약 블록을 쓰는 여러 객체와 여러 호출 자리.
// 기록은 제약 블록으로 찾으므로, 같은 클래스의 크기·상태가 다른 두 객체를 번갈아 풀면 한 기록을 서로 덮어쓴다.
// with 절은 호출 자리마다 다른 블록이고, with 절이 읽는 호출한 쪽의 변수는 호출마다 바뀐다. 기반 클래스의 제약을 물려받은 객체도 본다.
class Base;
  rand bit [13:0] a[];
  int unsigned top;
  constraint up { foreach (a[i]) { a[i] <= top; if (i > 0) a[i] >= a[i-1] + 1; } }
  function new(int n, int unsigned t); a = new[n]; top = t; endfunction
  function bit baseOk();
    foreach (a[i]) if (a[i] > top || (i > 0 && a[i] < a[i-1] + 1)) return 0;
    return 1;
  endfunction
  virtual function bit ok();
    foreach (a[i]) if (a[i] > top || (i > 0 && a[i] < a[i-1] + 1)) return 0;
    return 1;
  endfunction
endclass

class Even extends Base;
  constraint ev { foreach (a[i]) a[i][0] == 1'b0; }
  function new(int n, int unsigned t); super.new(n, t); endfunction
  virtual function bit ok();
    foreach (a[i]) if (a[i][0]) return 0;
    return super.ok();
  endfunction
endclass

module top;
  function automatic bit first(Base b, bit [13:0] v); return b.randomize() with { a[0] == v; }; endfunction
  function automatic bit last(Base b, bit [13:0] v); return b.randomize() with { a[119] == v; }; endfunction
  initial begin
    Base x, y, z; Even e; Base hs[4]; int bad; bit [13:0] kx[], ky[];
    x = new(120, 5000); y = new(80, 200); bad = 0;
    repeat (4) begin
      if (!x.randomize() || !x.ok()) bad++;
      kx = x.a;
      if (!y.randomize() || !y.ok()) bad++;
      if (x.a != kx) bad++;
      ky = y.a;
    end
    if (y.a != ky || x.a.size() != 120 || y.a.size() != 80) bad++;
    $display("two objects, different sizes %s", bad == 0 ? "PASS" : "FAIL");
    z = new(120, 119); bad = 0;                                   // 해가 하나뿐이다: 0..119
    repeat (3) begin
      if (!x.randomize() || !x.ok()) bad++;
      if (!z.randomize() || !z.ok() || z.a[0] != 0 || z.a[119] != 119) bad++;
    end
    z.top = 118; if (z.randomize()) bad++;
    if (!x.randomize() || !x.ok()) bad++;
    $display("same size, different state %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    for (int k = 0; k < 5; k++) begin
      if (!first(x, 14'(k * 100)) || !x.ok() || x.a[0] != k * 100) bad++;
      if (!last(x, 14'(4000 + k)) || !x.ok() || x.a[119] != 4000 + k) bad++;
      if (!x.randomize() || !x.ok()) bad++;
    end
    if (first(x, 14'd4882)) bad++;                                // 4882 + 119 > 5000
    if (!first(x, 14'd4881) || !x.ok() || x.a[119] != 5000) bad++;
    if (last(x, 14'd118)) bad++;
    if (!last(x, 14'd119) || !x.ok() || x.a[0] != 0) bad++;
    $display("with clauses %s", bad == 0 ? "PASS" : "FAIL");
    e = new(100, 300); bad = 0;
    repeat (3) begin
      if (!e.randomize() || !e.ok()) bad++;
      if (!x.randomize() || !x.ok()) bad++;
    end
    e.top = 198; if (!e.randomize() || !e.ok() || e.a[99] != 198) bad++;   // 짝수 100개: 0, 2, …, 198
    e.top = 197; if (e.randomize()) bad++;
    e.ev.constraint_mode(0); if (!e.randomize() || !e.baseOk()) bad++;
    $display("derived class %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    foreach (hs[k]) hs[k] = (k % 2) ? Even::new(90, 1000 + k) : Base::new(90, 1000 + k);
    repeat (3) foreach (hs[k]) if (!hs[k].randomize() || !hs[k].ok()) bad++;
    foreach (hs[k]) if (!hs[k].ok()) bad++;
    $display("array of handles %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
