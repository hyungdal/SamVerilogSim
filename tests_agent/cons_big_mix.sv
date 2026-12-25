// 큰 배열의 제약과 다른 기능의 조합: soft, dist, solve-before, randc, 난수 인자의 함수 호출, with 절, 담긴 객체.
class Soft;
  rand bit [9:0] a[200];
  constraint up { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint pref { foreach (a[i]) soft a[i] == 10'd300; }           // 모두 지킬 수 있다
  constraint ends { a[0] <= 10'd300; a[199] >= 10'd300; }
endclass

class Soft2;
  rand bit [9:0] a[200];
  constraint up { foreach (a[i]) if (i > 0) a[i] > a[i-1]; }
  constraint pref { soft a[0] == 10'd5; soft a[199] == 10'd204; soft a[100] == 10'd0; }   // 마지막 것은 지킬 수 없다
endclass

class Dist;
  rand bit [7:0] a[150];
  constraint up { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint d { foreach (a[i]) a[i] dist {[0:9] := 1, [100:109] := 1, 200 := 0}; }
  function bit ok();
    foreach (a[i]) begin
      if (i > 0 && a[i] < a[i-1]) return 0;
      if (!(a[i] <= 9 || (a[i] >= 100 && a[i] <= 109))) return 0;
    end
    return 1;
  endfunction
endclass

class Order;
  rand bit [9:0] a[200];
  rand bit [9:0] top;
  randc bit [2:0] step;
  constraint up { foreach (a[i]) { if (i > 0) a[i] >= a[i-1]; a[i] <= top; } }
  constraint ord { solve top before a; a[0] == step; top >= 10'd7; }
  function bit ok();
    foreach (a[i]) if ((i > 0 && a[i] < a[i-1]) || a[i] > top) return 0;
    return a[0] == step && top >= 7;
  endfunction
endclass

class Fn;
  rand bit [9:0] a[120];
  rand bit [3:0] k;
  function bit [9:0] base(bit [3:0] x); return 10'(x) * 10'd20; endfunction
  constraint up { foreach (a[i]) if (i > 0) a[i] > a[i-1]; a[0] == base(k); }
  function bit ok(); foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) return 0; return a[0] == k * 20; endfunction
endclass

class Leaf; rand bit [9:0] v[100]; constraint up { foreach (v[i]) if (i > 0) v[i] >= v[i-1]; } endclass
class Holder;
  rand Leaf l, r;
  constraint lr { l.v[99] < r.v[0]; }
  function new(); l = new; r = new; endfunction
  function bit ok();
    foreach (l.v[i]) if (i > 0 && (l.v[i] < l.v[i-1] || r.v[i] < r.v[i-1])) return 0;
    return l.v[99] < r.v[0];
  endfunction
endclass

module top;
  initial begin
    Soft s; Soft2 s2; Dist d; Order o; Fn f; Holder h; int bad; bit [7:0] seen;
    s = new; bad = 0;
    repeat (3) begin if (!s.randomize()) bad++; foreach (s.a[i]) if (s.a[i] != 300) bad++; end
    if (!s.randomize() with { a[100] == 10'd400; }) bad++;            // with 절이 soft보다 세다
    if (s.a[100] != 400 || s.a[0] != 300 || s.a[99] != 300 || s.a[199] < 400) bad++;
    s2 = new; repeat (3) begin
      if (!s2.randomize() || s2.a[0] != 5 || s2.a[199] != 204) bad++;
      foreach (s2.a[i]) if (s2.a[i] != i + 5) bad++;
    end
    $display("soft %s", bad == 0 ? "PASS" : "FAIL");
    d = new; bad = 0;
    repeat (20) if (!d.randomize() || !d.ok()) bad++;
    $display("dist %s", bad == 0 ? "PASS" : "FAIL");
    o = new; bad = 0; seen = 0;
    repeat (8) begin if (!o.randomize() || !o.ok()) bad++; if (seen[o.step]) bad++; seen[o.step] = 1; end
    if (seen != 8'hff) bad++;                                         // randc: 여덟 번에 여덟 값이 한 번씩
    $display("solve before, randc %s", bad == 0 ? "PASS" : "FAIL");
    f = new; bad = 0; repeat (5) if (!f.randomize() || !f.ok()) bad++;
    if (!f.randomize() with { k == 4'd15; a[119] == 10'd419; } || !f.ok() || f.a[60] != 360) bad++;
    $display("function %s", bad == 0 ? "PASS" : "FAIL");
    h = new; bad = 0; repeat (5) if (!h.randomize() || !h.ok()) bad++;
    h.r.rand_mode(0); foreach (h.r.v[i]) h.r.v[i] = 3;
    repeat (2) if (!h.randomize() || h.l.v[99] >= 3 || h.r.v[0] != 3) bad++;
    foreach (h.r.v[i]) h.r.v[i] = 0; if (h.randomize()) bad++;         // l.v[99] < 0은 없다
    $display("nested objects %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
