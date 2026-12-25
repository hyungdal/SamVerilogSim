// 해가 드문드문한 제약(나머지, 떨어진 값들, 구멍 난 구간)의 분포와 난수 나눗수. 빈도는 넉넉한 범위로 본다(출력은 난수열과 무관하다)
class M16; rand bit [15:0] x; constraint c { x % 1000 == 3; } endclass                    // 해 66개
class M32; rand bit [31:0] x; constraint c { x % 1000 == 3; } endclass
class M64; rand bit [63:0] x; constraint c { x % 13 == 5; } endclass
class M96; rand bit [95:0] x; constraint c { x % 11 == 2; } endclass
class Ms;  rand int x; constraint c { x % 1000 == -3; } endclass                          // 음수만
class Few; rand int x; constraint c { x inside {-3, 4, 1 << 20}; } endclass               // 서로 먼 값 셋
class Hole; rand int x; constraint c { x inside {[-100:200]}; x % 7 == 3; } endclass      // 3, 10, …, 199: 29개
class Two; rand bit [31:0] x; constraint c { x inside {[5:1000], [70000:70010]}; } endclass
class Iv;  rand bit [31:0] x; constraint c { x > 100 && x < 200; } endclass               // 구간은 고르게
class Dv;  rand bit [31:0] x, y; constraint c { x % y == 17; } endclass                   // 나눗수도 난수
class Mu;  rand bit [15:0] a, b, p; constraint c { a * b == p; a > 1; b > 1; p > 5; } endclass
module t;
  M16 m16 = new; M32 m32 = new; M64 m64 = new; M96 m96 = new; Ms ms = new; Few few = new; Hole hole = new; Two two = new; Iv iv = new; Dv dv = new; Mu mu = new;
  int fails = 0; int h[int]; int lo, hi;
  task bad(string n); fails++; $display("BAD %s", n); endtask
  task range(string n, int cnt, int mn, int mx);   // h의 값 가짓수가 cnt고 빈도가 모두 [mn, mx]인가
    lo = 1 << 30; hi = 0; foreach (h[k]) begin if (h[k] < lo) lo = h[k]; if (h[k] > hi) hi = h[k]; end
    if (h.num() != cnt || lo < mn || hi > mx) begin fails++; $display("BAD %s: %0d values, counts %0d..%0d", n, h.num(), lo, hi); end
    h.delete();
  endtask
  initial begin
    repeat (3300) begin if (!m16.randomize() || m16.x % 1000 != 3) bad("m16"); h[m16.x]++; end
    range("m16", 66, 12, 100);                                                           // 평균 50. 같은 토막에 든 해는 절반쯤 나온다
    repeat (800) begin if (!m32.randomize() || m32.x % 1000 != 3) bad("m32"); h[m32.x >> 28]++; end
    range("m32", 16, 20, 90);
    repeat (400) begin if (!m64.randomize() || m64.x % 13 != 5) bad("m64"); h[m64.x >> 60]++; end
    range("m64", 16, 8, 50);
    repeat (320) begin if (!m96.randomize() || m96.x % 11 != 2) bad("m96"); h[m96.x >> 92]++; end
    range("m96", 16, 5, 45);
    repeat (400) begin if (!ms.randomize() || ms.x % 1000 != -3 || ms.x >= 0) bad("ms"); h[(ms.x >> 27) & 15]++; end
    range("ms", 16, 8, 50);
    repeat (300) begin if (!few.randomize() || !(few.x inside {-3, 4, 1 << 20})) bad("few"); h[few.x]++; end
    range("few", 3, 30, 240);
    repeat (1450) begin if (!hole.randomize() || hole.x % 7 != 3 || hole.x < 3 || hole.x > 199) bad("hole"); h[hole.x]++; end
    range("hole", 29, 15, 110);
    repeat (400) begin if (!two.randomize() || !(two.x inside {[5:1000], [70000:70010]})) bad("two"); h[two.x > 1000]++; end
    range("two", 2, 1, 399);
    repeat (4950) begin if (!iv.randomize() || iv.x <= 100 || iv.x >= 200) bad("iv"); h[iv.x]++; end
    range("iv", 99, 20, 90);
    repeat (40) begin if (!dv.randomize() || dv.y <= 17 || dv.x % dv.y != 17) bad("dv"); h[dv.y >> 30]++; end
    range("dv", 4, 1, 30);
    repeat (30) if (!mu.randomize() || 16'(mu.a * mu.b) != mu.p || mu.a < 2 || mu.b < 2 || mu.p < 6) bad("mu");
    $display("fails=%0d", fails);
  end
endmodule
