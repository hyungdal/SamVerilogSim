// 두 갈래가 모두 원소의 식인 합과 다른 기능의 조합(세션 50): 원소끼리의 순서, 값이 열린 합(`<`), 난수 변수인 목표, solve-before, soft, dist, 난수 조건(`m -> …`),
// 객체 배열의 멤버, `randomize() with`, 같은 배열의 그냥 합(작은 배열), 함수 호출의 인자.
class It; rand int v; constraint c { v inside {[-9:20]}; } endclass
class M #(int K = 0);
  rand int b[100]; rand int y; rand bit m; int t;
  constraint r { foreach (b[i]) b[i] inside {[-9:20]}; }
  constraint c {
    if (K == 0) { b.sum() with (item.index % 2 ? item : -item) == t; b[0] < b[1]; b[1] < b[2]; b[98] == b[99]; }
    if (K == 1) { b.sum() with (item.index % 2 ? item : -item) < t; b.sum() with (item.index % 2 ? item : -item) > t - 9; }
    if (K == 2) { b.sum() with (item.index < 50 ? item + 1 : 2 - item) == y; y inside {[300:310]}; solve y before b; }
    if (K == 3) { b.sum() with (item.index % 2 ? item : -item) == t; soft b[3] == 20; soft b[4] == 20; b[5] dist {-9 := 1, 20 := 1}; }
    if (K == 4) { m -> b.sum() with (item.index % 2 ? item : -item) == t; !m -> b.sum() with (item.index % 2 ? -item : item) == t; }
    if (K == 5) { b.sum() with (item.index % 2 ? item : -item) == sq(y); y inside {[3:9]}; }
  }
  function int sq(int x); return x * x; endfunction
  function int alt(); int s = 0; foreach (b[i]) begin s += i % 2 ? b[i] : -b[i]; if (b[i] < -9 || b[i] > 20) return 1 << 30; end return s; endfunction
endclass
class O;
  rand It o[64]; int t;
  function new(); foreach (o[i]) o[i] = new; endfunction
  constraint c { o.sum() with (item.index % 2 ? item.v : -item.v) == t; }
  function int alt(); int s = 0; foreach (o[i]) s += i % 2 ? o[i].v : -o[i].v; return s; endfunction
endclass
class S;   // 같은 배열에 그냥 합도 걸린다: 짝수 자리의 합과 홀수 자리의 합이 둘 다 정해진다
  rand int b[12]; int t, s;
  constraint c { foreach (b[i]) b[i] inside {[-9:20]}; b.sum() with (item.index % 2 ? item : -item) == t; b.sum() == s; }
  function int ok(); int a = 0, e = 0; foreach (b[i]) begin a += i % 2 ? b[i] : -b[i]; e += b[i]; end return a == t && e == s; endfunction
endclass
module top;
  M #(0) m0 = new; M #(1) m1 = new; M #(2) m2 = new; M #(3) m3 = new; M #(4) m4 = new; M #(5) m5 = new; O o = new; S s = new; M #(9) m9 = new;
  int bad, n20, s2, lo, hi;
  initial begin
    bad = 0; m0.t = 77; repeat (3) if (!m0.randomize() || m0.alt() != 77 || m0.b[0] >= m0.b[1] || m0.b[1] >= m0.b[2] || m0.b[98] != m0.b[99]) bad++;
    $display("order between elements %s", bad ? "FAIL" : "PASS");
    bad = 0; m1.t = -400; repeat (5) if (!m1.randomize() || m1.alt() >= -400 || m1.alt() <= -409) bad++;
    $display("open sum %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (5) begin if (!m2.randomize()) bad++; s2 = 0; foreach (m2.b[i]) s2 += i < 50 ? m2.b[i] + 1 : 2 - m2.b[i]; if (s2 != m2.y || m2.y < 300 || m2.y > 310) bad++; end
    $display("random target with solve-before %s", bad ? "FAIL" : "PASS");
    bad = 0; n20 = 0; m3.t = 100; repeat (10) begin if (!m3.randomize() || m3.alt() != 100 || m3.b[3] != 20 || m3.b[4] != 20 || (m3.b[5] != -9 && m3.b[5] != 20)) bad++; n20 += m3.b[5] == 20; end
    if (n20 == 0 || n20 == 10) bad++;
    m3.t = -1450; if (!m3.randomize() || m3.alt() != -1450 || m3.b[3] != -9 || m3.b[4] != 20 || m3.b[5] != -9) bad++;   // soft는 진다. b[5]는 20이 막혀 -9다
    $display("soft and dist %s", bad ? "FAIL" : "PASS");
    bad = 0; lo = 0; hi = 0; m4.t = 600; repeat (8) begin if (!m4.randomize() || m4.alt() != (m4.m ? 600 : -600)) bad++; if (m4.m) hi++; else lo++; end
    if (!lo || !hi) bad++;
    $display("random condition picks the sign %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (5) if (!m5.randomize() || m5.alt() != m5.y * m5.y || m5.y < 3 || m5.y > 9) bad++;
    $display("target from a function call %s", bad ? "FAIL" : "PASS");
    bad = 0; o.t = -250; repeat (3) if (!o.randomize() || o.alt() != -250) bad++;
    $display("member of an object array %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (3) begin if (!m9.randomize() with { b.sum() with (item.index % 4 < 2 ? 2 * item : -3 * item) == 501; }) bad++; s2 = 0; foreach (m9.b[i]) s2 += i % 4 < 2 ? 2 * m9.b[i] : -3 * m9.b[i]; if (s2 != 501) bad++; end
    $display("randomize() with %s", bad ? "FAIL" : "PASS");
    bad = 0; s.t = 10; s.s = 60; repeat (3) if (!s.randomize() || !s.ok()) bad++; s.t = -3; s.s = 5; repeat (3) if (!s.randomize() || !s.ok()) bad++;
    s.t = 3; s.s = 6; if (s.randomize()) bad++;   // 두 합의 홀짝이 다르다
    $display("plain sum over the same array %s", bad ? "FAIL" : "PASS");
  end
endmodule
