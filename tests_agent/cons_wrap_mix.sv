// 잘려 도는 합과 다른 기능의 조합. 한 배열에 걸린 잘려 도는 합과 int로 넓힌 합, solve-before, 빈 곳이 있는 값 집합({0, 100}의 합),
// unique인 원소, 큐와 `randomize() with`, dist가 걸린 결과 변수, `+`로 이은 36항, 견주기(`<`)와 inside로 건 결과.
class Two; rand bit [7:0] a[512]; constraint c { a.sum() == 8'd200; a.sum() with (int'(item)) inside {[60000:61000]}; } endclass
class Sb; rand bit [7:0] a[300]; rand bit [1:0] m; constraint c { a.sum() == 8'd50; m == 0 -> a[0] < 5; solve m before a; } endclass
class Hole; rand bit [7:0] a[200]; constraint c { foreach (a[i]) a[i] inside {0, 100}; a.sum() == 8'd44; } endclass
class Uq; rand bit [7:0] a[40]; constraint c { unique {a}; a.sum() == 8'd3; } endclass
class Q; rand bit [7:0] q[$]; constraint c { q.size() == 400; } endclass
class Ds; rand bit [7:0] a[256]; rand bit [7:0] y; constraint c { a.sum() == y; y dist {3 := 1, 250 := 1}; } endclass
class Plus; rand bit [7:0] v[36];
  constraint c { v[0]+v[1]+v[2]+v[3]+v[4]+v[5]+v[6]+v[7]+v[8]+v[9]+v[10]+v[11]+v[12]+v[13]+v[14]+v[15]+v[16]+v[17]+v[18]+v[19]+v[20]+v[21]+v[22]+v[23]+v[24]+v[25]+v[26]+v[27]+v[28]+v[29]+v[30]+v[31]+v[32]+v[33]+v[34]+v[35] == 8'd9; }
endclass
class Cmp; rand bit [7:0] a[512]; constraint c { a.sum() < 8'd10; } endclass
class In; rand bit [7:0] a[512]; constraint c { a.sum() inside {8'd7, [8'd250:8'd252]}; } endclass
module top;
  function automatic int tot(bit [7:0] a[]); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
  initial begin
    Two t; Sb sb; Hole h; Uq u; Q q; Ds d; Plus p; Cmp c; In n; int bad, s, seen[int];
    t = new; bad = 0;
    repeat (5) begin if (!t.randomize()) bad++; s = tot(t.a); if (s % 256 != 200 || s < 60000 || s > 61000) bad++; end
    $display("wrapped sum and widened sum on one array %s", bad ? "FAIL" : "PASS");
    sb = new; bad = 0; seen.delete();
    repeat (12) begin if (!sb.randomize()) bad++; if (tot(sb.a) % 256 != 50) bad++; if (sb.m == 0 && sb.a[0] >= 5) bad++; seen[sb.m] = 1; end
    $display("solve-before %s", bad == 0 && seen.num() >= 3 ? "PASS" : "FAIL");
    h = new; bad = 0; seen.delete();
    repeat (8) begin if (!h.randomize()) bad++; s = tot(h.a); if (s % 256 != 44) bad++; foreach (h.a[i]) if (h.a[i] != 0 && h.a[i] != 100) bad++; seen[s] = 1; end
    $display("value set with holes %s", bad == 0 && seen.num() >= 2 ? "PASS" : "FAIL");
    u = new; bad = 0;
    repeat (5) begin if (!u.randomize()) bad++; if (tot(u.a) % 256 != 3) bad++; foreach (u.a[i]) foreach (u.a[j]) if (i < j && u.a[i] == u.a[j]) bad++; end
    $display("unique elements %s", bad ? "FAIL" : "PASS");
    q = new; bad = 0;
    repeat (5) begin if (!q.randomize() with { q.sum() == 8'd99; }) bad++; if (q.q.size() != 400 || tot(q.q) % 256 != 99) bad++; end
    $display("queue and randomize() with %s", bad ? "FAIL" : "PASS");
    d = new; bad = 0; seen.delete();
    repeat (16) begin if (!d.randomize()) bad++; if (tot(d.a) % 256 != d.y || (d.y != 3 && d.y != 250)) bad++; seen[d.y] = 1; end
    $display("dist on the result %s", bad == 0 && seen.num() == 2 ? "PASS" : "FAIL");
    p = new; bad = 0;
    repeat (5) begin if (!p.randomize()) bad++; if (tot(p.v) % 256 != 9) bad++; end
    $display("36 terms joined by + %s", bad ? "FAIL" : "PASS");
    c = new; n = new; bad = 0; seen.delete();
    repeat (12) begin
      if (!c.randomize()) bad++; if (tot(c.a) % 256 >= 10) bad++;
      if (!n.randomize()) bad++; s = tot(n.a) % 256; if (s != 7 && (s < 250 || s > 252)) bad++; seen[s] = 1; end
    $display("result under < and inside %s", bad == 0 && seen.num() >= 3 ? "PASS" : "FAIL");
  end
endmodule
