// 축약 메서드를 둘씩 묶어 계산해도 값이 같아야 한다: product, and, or, xor, with 절(item.index 포함), 큐와 연관 배열, 내려가는 범위의 고정 배열.
// 원소 수는 홀수와 2의 거듭제곱 앞뒤로 둔다(짝이 없는 원소가 다음 단으로 그대로 올라간다).
class Ops #(int N = 37);
  rand bit [7:0] a[N];
  constraint cx { a.xor() == (8'h5a | 8'(N % 2)); }   // and()가 1이면 모두 홀수라, 홀수 개의 xor는 홀수다
  constraint ca { a.and() == 8'h01; }
  constraint co { a.or() == 8'h7f; }
  constraint cs { a.sum() with (int'(item[3:0])) == 5 * N + 2; }
  function bit ok();
    bit [7:0] x, n, o; int s;
    x = 0; n = 8'hff; o = 0; s = 0;
    foreach (a[i]) begin x ^= a[i]; n &= a[i]; o |= a[i]; s += a[i][3:0]; end
    return x == (8'h5a | 8'(N % 2)) && n == 8'h01 && o == 8'h7f && s == 5 * N + 2;
  endfunction
endclass

class Prod;   // 곱: 16비트에서 돈다. 홀수끼리의 곱은 홀수다
  rand bit [15:0] a[11];
  constraint c { a.product() == 16'd12345; foreach (a[i]) a[i] != 1; }
  function bit ok(); bit [15:0] p; p = 1; foreach (a[i]) begin p *= a[i]; if (a[i] == 1) return 0; end return p == 16'd12345; endfunction
endclass

class Idx;    // with 절이 item.index를 쓴다: 자리마다 가중치가 다르다
  rand bit [3:0] a[21];
  constraint c { a.sum() with (int'(item) * (item.index + 1)) == 777; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i] * (i + 1); return s == 777; endfunction
endclass

class Cnt;    // 조건을 세는 합: 정확히 일곱 개만 200보다 크다
  rand bit [7:0] q[$];
  constraint c { q.size() == 75; q.sum() with (int'(item > 200)) == 7; }
  function bit ok(); int s; s = 0; foreach (q[i]) s += q[i] > 200; return q.size() == 75 && s == 7; endfunction
endclass

class Asc;    // 연관 배열과 내려가는 범위의 고정 배열
  rand byte unsigned m[int];
  rand byte unsigned d[40:2];
  constraint c { m.sum() with (int'(item)) == 999; d.sum() with (int'(item)) == m.sum() with (int'(item)) + 1; }
  function new(); for (int i = 0; i < 13; i++) m[i * i - 50] = 0; endfunction
  function bit ok();
    int s, t; s = 0; t = 0;
    foreach (m[k]) s += m[k];
    foreach (d[i]) t += d[i];
    return m.size() == 13 && s == 999 && t == 1000;
  endfunction
endclass

module top;
  initial begin
    Ops #(37) o37; Ops #(64) o64; Ops #(5) o3; Prod p; Idx x; Cnt c; Asc a; int bad;
    o37 = new; o64 = new; o3 = new; bad = 0;
    repeat (3) begin
      if (!o37.randomize() || !o37.ok()) bad++;
      if (!o64.randomize() || !o64.ok()) bad++;
      if (!o3.randomize() || !o3.ok()) bad++;
    end
    $display("and or xor sum %s", bad ? "FAIL" : "PASS");
    p = new; bad = 0; repeat (3) if (!p.randomize() || !p.ok()) bad++;
    $display("product %s", bad ? "FAIL" : "PASS");
    x = new; bad = 0; repeat (3) if (!x.randomize() || !x.ok()) bad++;
    $display("index weights %s", bad ? "FAIL" : "PASS");
    c = new; bad = 0; repeat (3) if (!c.randomize() || !c.ok()) bad++;
    $display("count %s", bad ? "FAIL" : "PASS");
    a = new; bad = 0; repeat (3) if (!a.randomize() || !a.ok()) bad++;
    $display("assoc and descending %s", bad ? "FAIL" : "PASS");
  end
endmodule
