// 엄격한 사슬의 자리 세기가 해를 버리지 않는지: 큰 사슬에서 두세 원소만 남기고 고정해, 남은 원소의 가능한 조합이 모두 나오고 그 밖의 값은 나오지 않는지 본다.
// 가장 드문 조합도 1/27보다는 자주 나오므로 400번에 한 번도 안 나올 확률은 1e-6보다 작다. 조합의 수만 찍는다(빈도는 찍지 않는다).
class Ch #(int N = 80);
  rand int a[N]; bit pin[N]; int pv[N]; int top; bit lim;
  constraint c { foreach (a[i]) { if (i > 0) a[i] > a[i-1]; if (pin[i]) a[i] == pv[i]; if (lim) a[i] < top; } }
endclass

class U #(int N = 80);
  rand bit [31:0] a[N]; bit pin[N]; bit [31:0] pv[N];
  constraint c { foreach (a[i]) { if (i > 0) a[i] > a[i-1]; if (pin[i]) a[i] == pv[i]; } }
endclass

class Mx #(int N = 80);       // 홀수 자리는 같아도 된다. sel이면 모두 엄격하다(난수 조건). a[i] > u는 부호 없는 견주기라 음수는 모두 지킨다
  rand int a[N]; rand bit sel; bit pin[N]; int pv[N]; bit [31:0] u;
  constraint c { foreach (a[i]) { if (i > 0) { if (i % 2) a[i] >= a[i-1]; else a[i] > a[i-1]; sel -> a[i] > a[i-1]; } if (pin[i]) a[i] == pv[i]; a[i] > u; } }
endclass

module top;
  Ch #(80) c; U #(80) u; Mx #(80) m;
  // a[from +: n]만 남기고 a[i] = base + (i - from)로 고정한다. 남은 원소는 base부터 room개의 값에서 고른다
  function automatic void setup(int from, int n, int base, int room);
    foreach (c.pin[i]) begin c.pin[i] = !(i >= from && i < from + n); c.pv[i] = i < from ? base - (from - i) : base + room + (i - from - n); end
  endfunction
  function automatic int combos(int from, int n, int base, int room, output int bad);
    int seen[int], key;
    bad = 0;
    repeat (400) begin
      if (!c.randomize()) bad++;
      key = 0; for (int j = 0; j < n; j++) begin int d = c.a[from + j] - base; if (d < 0 || d >= room) bad++; key = key * 16 + d; if (j > 0 && c.a[from + j] <= c.a[from + j - 1]) bad++; end
      seen[key] = 1; end
    return seen.num();
  endfunction
  initial begin
    int bad, n, seen[int];
    c = new;
    setup(30, 2, 5000, 4); n = combos(30, 2, 5000, 4, bad); $display("mid 2 of 4: combos=%0d bad=%0d", n, bad);              // 6
    setup(50, 3, -2, 5); n = combos(50, 3, -2, 5, bad); $display("across zero 3 of 5: combos=%0d bad=%0d", n, bad);           // 10
    setup(0, 2, -32'sh8000_0000, 3); n = combos(0, 2, -32'sh8000_0000, 3, bad); $display("first 2 of 3: combos=%0d bad=%0d", n, bad);   // 3: 앞에는 형의 가장 작은 값뿐
    setup(78, 2, 32'sh7fff_fffd, 3); n = combos(78, 2, 32'sh7fff_fffd, 3, bad); $display("last 2 of 3: combos=%0d bad=%0d", n, bad);  // 3: 뒤에는 형의 가장 큰 값뿐
    c.lim = 1; c.top = 9000; setup(78, 2, 8996, 4); n = combos(78, 2, 8996, 4, bad); $display("under limit 2 of 4: combos=%0d bad=%0d", n, bad);   // 6: 상수 한계 아래
    c.lim = 0; setup(40, 1, 77, 1); n = combos(40, 1, 77, 1, bad); $display("one of 1: combos=%0d bad=%0d", n, bad);       // 1
    // 부호 없는 32비트에서 맨 위 비트를 넘는 자리
    u = new; bad = 0;
    foreach (u.pin[i]) begin u.pin[i] = !(i == 20 || i == 21); u.pv[i] = i < 20 ? 32'h7fff_fffe - (20 - i) : 32'h8000_0002 + (i - 22); end
    repeat (400) begin bit [31:0] d0, d1; if (!u.randomize()) bad++; d0 = u.a[20] - 32'h7fff_fffe; d1 = u.a[21] - 32'h7fff_fffe; if (d0 >= 4 || d1 >= 4 || d1 <= d0) bad++; seen[d0 * 16 + d1] = 1; end
    $display("across top bit 2 of 4: combos=%0d bad=%0d", seen.num(), bad);                                                      // 6
    // 같아도 되는 자리가 낀 사슬: a[30] > a[29], a[31] >= a[30], a[32] > a[31]. 값 셋에서 (0,0) (0,1) (0,2) (1,1) (1,2) (2,2)
    m = new; m.u = 2; bad = 0; seen.delete();
    foreach (m.pin[i]) begin m.pin[i] = !(i == 30 || i == 31); m.pv[i] = i < 30 ? -1001 - (29 - i) : -997 + (i - 32); end
    repeat (400) begin int d0, d1; if (!m.randomize()) bad++; d0 = m.a[30] + 1000; d1 = m.a[31] + 1000; if (d0 < 0 || d1 > 2 || d1 < d0 || (m.sel && d1 == d0)) bad++; seen[d0 * 16 + d1] = 1; end
    $display("with equal 2 of 3: combos=%0d bad=%0d", seen.num(), bad);                                                         // 6
    // int의 가장 작은 값 7개: 부호 없이 보면 u보다 크다
    bad = 0; seen.delete();
    foreach (m.pin[i]) begin m.pin[i] = i != 0; m.pv[i] = -32'sh8000_0000 + 6 + (i - 1); end
    repeat (400) begin if (!m.randomize()) bad++; if (m.a[0] > -32'sh8000_0000 + 6) bad++; seen[m.a[0]] = 1; end
    $display("unsigned limit 1 of 7: combos=%0d bad=%0d", seen.num(), bad);                                                     // 7
  end
endmodule
