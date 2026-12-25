// 펼친 논리식 다시 쓰기와 다른 기능의 조합: 다 편 뒤에 더하는 것(randc의 순환, soft, dist)과
// 여러 번 펴는 것(난수 인자의 함수 호출, 제약으로 정하는 배열 크기)이 지난 기록과 섞여도 되는지 본다.
class Cyc;
  rand bit [11:0] a[130];
  randc bit [3:0] k;
  constraint c { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; a[0][3:0] == k; }
  function bit ok(); foreach (a[i]) if (i > 0 && a[i] < a[i-1]) return 0; return a[0][3:0] == k; endfunction
endclass

class Soft;
  rand bit [11:0] a[130];
  int want;
  constraint c { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; soft a[64] == want; a[0] >= 12'd100; }
  function bit ok(); foreach (a[i]) if (i > 0 && a[i] < a[i-1]) return 0; return a[0] >= 100; endfunction
endclass

class Dist;
  rand bit [11:0] a[130];
  int w0, w1;
  constraint c { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; a[129] dist {12'd7 := w0, 12'd4000 := w1}; }
  function bit ok(); foreach (a[i]) if (i > 0 && a[i] < a[i-1]) return 0; return 1; endfunction
endclass

class Fn;
  rand bit [11:0] a[130];
  rand bit [3:0] k;
  int mul;
  function bit [11:0] base(bit [3:0] x); return 12'(x) * 12'(mul); endfunction
  constraint c { foreach (a[i]) if (i > 0) a[i] > a[i-1]; a[0] == base(k); }
  function bit ok(); foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) return 0; return a[0] == k * mul; endfunction
endclass

class Sized;
  rand bit [11:0] q[$];
  int lo;
  constraint s { q.size() inside {[lo:lo + 10]}; }
  constraint c { foreach (q[i]) if (i > 0) q[i] > q[i-1]; }
  function bit ok(); foreach (q[i]) if (i > 0 && q[i] <= q[i-1]) return 0; return q.size() >= lo && q.size() <= lo + 10; endfunction
endclass

class Before;
  rand bit [11:0] a[130];
  rand bit flip;
  constraint c { solve flip before a; foreach (a[i]) if (i > 0) { if (flip) a[i] >= a[i-1]; else a[i] <= a[i-1]; } }
  function bit ok();
    foreach (a[i]) if (i > 0 && (flip ? a[i] < a[i-1] : a[i] > a[i-1])) return 0;
    return 1;
  endfunction
endclass

module top;
  initial begin
    Cyc c; Soft s; Dist d; Fn f; Sized z; Before b; int bad, n7, n4000, ups; bit [15:0] seen;
    c = new; bad = 0;
    repeat (3) begin                                              // 순환 셋: 열여섯 번마다 열여섯 값이 한 번씩
      seen = 0;
      repeat (16) begin if (!c.randomize() || !c.ok()) bad++; if (seen[c.k]) bad++; seen[c.k] = 1; end
      if (seen != 16'hffff) bad++;
    end
    $display("randc %s", bad == 0 ? "PASS" : "FAIL");
    s = new; bad = 0;
    s.want = 300; repeat (3) if (!s.randomize() || !s.ok() || s.a[64] != 300) bad++;
    s.want = 2000; repeat (2) if (!s.randomize() || !s.ok() || s.a[64] != 2000) bad++;
    s.want = 50; repeat (2) if (!s.randomize() || !s.ok() || s.a[64] == 50) bad++;        // 지킬 수 없는 soft는 버린다
    if (!s.randomize() with { a[64] == 12'd777; } || !s.ok() || s.a[64] != 777) bad++;
    s.want = 300; if (!s.randomize() || !s.ok() || s.a[64] != 300) bad++;
    $display("soft %s", bad == 0 ? "PASS" : "FAIL");
    d = new; bad = 0; n7 = 0; n4000 = 0;
    d.w0 = 1; d.w1 = 1; repeat (24) begin if (!d.randomize() || !d.ok()) bad++; if (d.a[129] == 7) n7++; else if (d.a[129] == 4000) n4000++; else bad++; end
    if (n7 == 0 || n4000 == 0) bad++;                             // 24번 가운데 한쪽만 나올 확률은 2^-23
    d.w0 = 0; repeat (4) if (!d.randomize() || !d.ok() || d.a[129] != 4000) bad++;        // 가중치도 상태다
    d.w0 = 1; d.w1 = 0; repeat (4) if (!d.randomize() || !d.ok() || d.a[129] != 7) bad++;
    $display("dist %s", bad == 0 ? "PASS" : "FAIL");
    f = new; bad = 0;
    f.mul = 20; repeat (4) if (!f.randomize() || !f.ok()) bad++;
    f.mul = 3; repeat (3) if (!f.randomize() || !f.ok()) bad++;
    f.mul = 20; repeat (2) if (!f.randomize() || !f.ok()) bad++;
    if (!f.randomize() with { k == 4'd15; } || !f.ok() || f.a[0] != 300) bad++;
    $display("function call %s", bad == 0 ? "PASS" : "FAIL");
    z = new; bad = 0;
    z.lo = 100; repeat (4) if (!z.randomize() || !z.ok()) bad++;
    z.lo = 140; repeat (3) if (!z.randomize() || !z.ok()) bad++;
    z.lo = 100; repeat (2) if (!z.randomize() || !z.ok()) bad++;
    z.lo = 0; repeat (2) if (!z.randomize() || !z.ok()) bad++;
    $display("constrained size %s", bad == 0 ? "PASS" : "FAIL");
    b = new; bad = 0; ups = 0;
    repeat (24) begin if (!b.randomize() || !b.ok()) bad++; ups += b.flip; end
    if (ups == 0 || ups == 24) bad++;
    $display("solve before %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
