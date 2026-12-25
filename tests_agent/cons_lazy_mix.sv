// 확인을 미루는 값 고르기와 다른 기능의 조합: 큰 사슬에 soft, dist, randc, solve-before, with 절, 난수 인덱스, 객체 배열, unique, 상태 함수, 합과 곱, 드문 값만 갖는 원소가 함께 걸린 경우.
// 미루는 길(사슬만 있는 묶음)과 미루지 않는 길(순서가 정해진 제약, 덧셈·곱셈이 든 묶음)이 한 호출에 섞여도 제약을 지켜야 한다.
class Soft #(int N = 300);
  rand int a[N];
  constraint c { foreach (a[i]) { a[i] inside {[-100000:100000]}; if (i > 0) a[i] >= a[i-1]; } soft a[0] == 7; }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < -100000 || a[i] > 100000) n++; if (i > 0 && a[i] < a[i-1]) n++; end return n; endfunction
endclass

class Dist #(int N = 300);
  rand int a[N]; rand int x;
  constraint c { x dist {10 := 1, 20 := 1}; foreach (a[i]) { if (i > 0) a[i] >= a[i-1]; a[i] >= x; a[i] <= x + 50; } }
  function int bad(); int n = 0; if (x != 10 && x != 20) n++; foreach (a[i]) begin if (a[i] < x || a[i] > x + 50) n++; if (i > 0 && a[i] < a[i-1]) n++; end return n; endfunction
endclass

class Cyc #(int N = 120);      // randc, 그리고 사슬의 원소에 건 solve-before
  rand int a[N]; randc bit [3:0] r; rand bit m;
  constraint c { foreach (a[i]) { if (i > 0) a[i] >= a[i-1]; a[i] >= r; a[i] < 1000; } m -> a[0] > 500; solve m before a[0]; }
  function int bad(); int n = 0; if (m && a[0] <= 500) n++; foreach (a[i]) begin if (a[i] < r || a[i] >= 1000) n++; if (i > 0 && a[i] < a[i-1]) n++; end return n; endfunction
endclass

class Idx #(int N = 300);      // 난수 인덱스가 사슬의 한 원소를 고른다
  rand int a[N]; rand int unsigned idx;
  constraint c { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; idx < N; a[idx] == 77; }
  function int bad(); int n = 0; if (idx >= N || a[idx] != 77) n++; foreach (a[i]) if (i > 0 && a[i] < a[i-1]) n++; return n; endfunction
endclass

class Item; rand int v; rand bit [7:0] tag; constraint r { v inside {[-1000000:1000000]}; } endclass
class Objs #(int N = 200);     // 객체 배열의 속성이 사슬을 이룬다
  rand Item it[N];
  function new(); foreach (it[i]) it[i] = new; endfunction
  constraint c { foreach (it[i]) if (i > 0) it[i].v >= it[i-1].v; }
  function int bad(); int n = 0; foreach (it[i]) begin if (it[i].v < -1000000 || it[i].v > 1000000) n++; if (i > 0 && it[i].v < it[i-1].v) n++; end return n; endfunction
endclass

class Uniq #(int N = 80);      // unique와 사슬: 엄격히 올라간다
  rand int a[N];
  constraint c { unique {a}; foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  function int bad(); int n = 0; foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) n++; return n; endfunction
endclass

class Fn #(int N = 300);       // 한계가 상태 함수에서 온다
  rand int a[N]; int step;
  function int floor(int i); return i * step - 5000; endfunction
  constraint c { foreach (a[i]) { a[i] >= floor(i); a[i] <= floor(i) + 100000; if (i > 0) a[i] >= a[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < floor(i) || a[i] > floor(i) + 100000) n++; if (i > 0 && a[i] < a[i-1]) n++; end return n; endfunction
endclass

class Arith #(int N = 300);    // 같은 호출에 덧셈·곱셈이 든 다른 묶음과, 사슬에 걸린 합
  rand int a[N]; rand bit [15:0] p, q, s[6]; rand int b[40];
  constraint c { foreach (a[i]) { a[i] < 5000; if (i > 0) a[i] >= a[i-1]; } }
  constraint d { p * q == 16'd3600; p > 1; q > 1; s.sum() == 16'd300; foreach (s[i]) s[i] < 80; }
  constraint e { foreach (b[i]) { b[i] inside {[0:1000]}; if (i > 0) b[i] >= b[i-1]; } b[0] + b[39] == 900; }
  function int bad(); int n = 0, t = 0;
    foreach (a[i]) begin if (a[i] >= 5000) n++; if (i > 0 && a[i] < a[i-1]) n++; end
    if (16'(p * q) != 3600 || p < 2 || q < 2) n++;
    foreach (s[i]) begin t += s[i]; if (s[i] >= 80) n++; end if (t != 300) n++;
    foreach (b[i]) begin if (b[i] < 0 || b[i] > 1000) n++; if (i > 0 && b[i] < b[i-1]) n++; end if (b[0] + b[39] != 900) n++;
    return n; endfunction
endclass

class Sparse #(int N = 300);   // 사슬의 몇 원소는 서로 먼 값 몇 개만 가질 수 있다: 범위에서 뽑은 후보가 다 실패해, 미룬 값이 있는 묶음을 다시 풀고 드문 해를 찾는 길로 간다
  rand int a[N];
  constraint c { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint d { a[60] inside {-2000000000, -7, 1 << 20}; a[150] inside {-1999999999, 3, 1 << 22, 1 << 29}; a[240] inside {12345, 1 << 30}; }
  function int bad(); int n = 0; foreach (a[i]) if (i > 0 && a[i] < a[i-1]) n++;
    if (!(a[60] inside {-2000000000, -7, 1 << 20})) n++; if (!(a[150] inside {-1999999999, 3, 1 << 22, 1 << 29})) n++; if (!(a[240] inside {12345, 1 << 30})) n++;
    return n; endfunction
endclass

module top;
  initial begin
    Soft #(300) so; Dist #(300) di; Cyc #(120) cy; Idx #(300) ix; Objs #(200) ob; Uniq #(80) uq; Fn #(300) fn; Arith #(300) ar; Sparse #(300) sp; int lo60[int];
    int bad, kept, seen10, seen20, got[16], full;
    so = new; bad = 0; kept = 0;
    repeat (3) begin if (!so.randomize()) bad++; bad += so.bad(); if (so.a[0] == 7) kept++; end
    repeat (2) begin if (!so.randomize() with { a[0] > 100; }) bad++; bad += so.bad(); if (so.a[0] <= 100) bad++; end   // soft는 꼭 지킬 제약에 밀린다
    repeat (2) begin if (!so.randomize() with { a[150] == 12345; }) bad++; bad += so.bad(); if (so.a[150] != 12345 || so.a[0] != 7) bad++; end
    $display("soft: bad=%0d kept=%0d", bad, kept);

    di = new; bad = 0; seen10 = 0; seen20 = 0;
    repeat (10) begin if (!di.randomize()) bad++; bad += di.bad(); if (di.x == 10) seen10++; else seen20++; end
    $display("dist: bad=%0d both=%0d", bad, seen10 > 0 && seen20 > 0);

    cy = new; bad = 0; full = 1;
    repeat (16) begin if (!cy.randomize()) bad++; bad += cy.bad(); got[cy.r]++; end
    foreach (got[i]) if (got[i] != 1) full = 0;
    $display("cyc: bad=%0d full=%0d", bad, full);

    ix = new; bad = 0;
    repeat (4) begin if (!ix.randomize()) bad++; bad += ix.bad(); end
    repeat (2) begin if (!ix.randomize() with { idx == 299; }) bad++; bad += ix.bad(); if (ix.idx != 299) bad++; end
    $display("idx: bad=%0d", bad);

    ob = new; bad = 0;
    repeat (4) begin if (!ob.randomize()) bad++; bad += ob.bad(); end
    $display("objs: bad=%0d", bad);

    uq = new; bad = 0;
    repeat (3) begin if (!uq.randomize()) bad++; bad += uq.bad(); end
    $display("uniq: bad=%0d", bad);

    fn = new; bad = 0;
    begin int st[3] = '{0, 300, 1000}; foreach (st[j]) begin fn.step = st[j]; if (!fn.randomize()) bad++; bad += fn.bad(); end end
    $display("fn: bad=%0d", bad);

    ar = new; bad = 0;
    repeat (4) begin if (!ar.randomize()) bad++; bad += ar.bad(); end
    $display("arith: bad=%0d", bad);

    sp = new; bad = 0;
    repeat (6) begin if (!sp.randomize()) bad++; bad += sp.bad(); lo60[sp.a[60]] = 1; end
    $display("sparse: bad=%0d several=%0d", bad, lo60.num() >= 2);
  end
endmodule
