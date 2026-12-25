// 범위가 넓은 사슬의 기본 동작(확인을 미루는 값 고르기, DESIGN.md "확인 미루기"): 32비트 원소가 이웃과 순서로 이어진 큰 배열.
// 값이 제약을 지키는지, 호출마다 달라지는지, 넓은 범위에 퍼지는지를 본다. 고치기 전 빌드는 네 배쯤 걸려 시간 한도(30초) 언저리다(Up이 호출당 3초쯤).
class Up #(int N = 1500);     // 부호 있는 원소가 올라간다. 위쪽만 막혀 있다
  rand int a[N];
  constraint c { foreach (a[i]) { a[i] < 1000; if (i > 0) a[i] >= a[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] >= 1000) n++; if (i > 0 && a[i] < a[i-1]) n++; end return n; endfunction
endclass

class UpU;                    // 부호 없는 원소, 넓은 상수 한계
  rand bit [31:0] a[1000];
  constraint c { foreach (a[i]) { a[i] < 32'hf000_0000; if (i > 0) a[i] >= a[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] >= 32'hf000_0000) n++; if (i > 0 && a[i] < a[i-1]) n++; end return n; endfunction
endclass

class Dn;                     // 한계가 없는 내림차순(같은 값도 된다)
  rand int a[1000];
  constraint c { foreach (a[i]) if (i > 0) a[i] <= a[i-1]; }
  function int bad(); int n = 0; foreach (a[i]) if (i > 0 && a[i] > a[i-1]) n++; return n; endfunction
endclass

class Q;                      // 동적 배열, 64비트 원소, 양쪽 끝이 상태 값으로 막혀 있다
  rand longint q[]; longint lo, hi;
  constraint c { foreach (q[i]) { q[i] >= lo; q[i] <= hi; if (i > 0) q[i] > q[i-1]; } }
  function int bad(); int n = 0; foreach (q[i]) begin if (q[i] < lo || q[i] > hi) n++; if (i > 0 && q[i] <= q[i-1]) n++; end return n; endfunction
endclass

module top;
  function automatic int distinct(const ref int v[]); int seen[int]; foreach (v[i]) seen[v[i]] = 1; return seen.num(); endfunction
  initial begin
    Up #(1500) u; UpU w; Dn d; Q q; int bad, vary, wide, many, first, v[]; longint span;
    u = new; bad = 0; vary = 0; wide = 0; many = 0;
    repeat (5) begin
      if (!u.randomize()) bad++; bad += u.bad();
      if (u.a[0] != first) vary++; first = u.a[0];
      span = longint'(u.a[1499]) - longint'(u.a[0]); if (span > 64'd1 << 30) wide++;
      v = new[1500]; foreach (u.a[i]) v[i] = u.a[i]; if (distinct(v) > 1000) many++;
    end
    $display("up: bad=%0d vary=%0d wide=%0d many=%0d", bad, vary >= 4, wide >= 1, many);

    w = new; bad = 0; vary = 0; many = 0; first = 0;
    repeat (3) begin
      if (!w.randomize()) bad++; bad += w.bad();
      if (int'(w.a[500]) != first) vary++; first = int'(w.a[500]);
      v = new[1000]; foreach (w.a[i]) v[i] = int'(w.a[i]); if (distinct(v) > 700) many++;
    end
    $display("upu: bad=%0d vary=%0d many=%0d", bad, vary >= 2, many);

    d = new; bad = 0; vary = 0; first = 0;
    repeat (3) begin
      if (!d.randomize()) bad++; bad += d.bad();
      if (d.a[999] != first) vary++; first = d.a[999];
    end
    $display("dn: bad=%0d vary=%0d", bad, vary >= 2);

    q = new; bad = 0; q.lo = -64'sd1 << 40; q.hi = 64'sd1 << 41;
    repeat (3) begin
      q.q = new[600];
      if (!q.randomize()) bad++; bad += q.bad(); if (q.q.size() != 600) bad++;
    end
    $display("q: bad=%0d", bad);
  end
endmodule
