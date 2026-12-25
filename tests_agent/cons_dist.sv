// dist의 가중치(18.5.4), solve ... before(18.5.10), 제약이 걸린 randc의 순환(18.4.2). 빈도는 넉넉한 범위로 본다
class Ds; rand bit [7:0] x; int w = 2; constraint c { x dist {1 := 1, [2:4] := w, [10:19] :/ 3, 200 := 0}; } endclass   // 1 : 6 : 3
class Dc; rand bit [7:0] x; rand bit m; constraint c { m -> x dist {5 := 1, 6 := 3}; !m -> x > 100; x != 5 || m; solve m before x; } endclass
class Dh; rand bit [3:0] x; constraint c { x dist {[0:3] :/ 90, [4:15] :/ 10}; x > 2; } endclass   // 3이 90%, 4~15가 10%
class Dd; rand bit [2:0] x; constraint c { x dist {0 := 4, default :/ 4}; } endclass
class De; rand bit [3:0] x, y; constraint c { x + y dist {3 := 1, 30 := 1}; } endclass
class Sb; rand bit s; rand bit [31:0] d; constraint c { s -> d == 0; solve s before d; } endclass
class Sn; rand bit s; rand bit [31:0] d; constraint c { s -> d == 0; } endclass
class Sa; rand bit [1:0] k; rand bit [7:0] q[3]; constraint c { foreach (q[i]) k == 3 -> q[i] == 0; solve k before q; } endclass
typedef enum { RED, GREEN, BLUE, BLACK, WHITE } col_t;
class Rc; randc bit [2:0] v; randc col_t e; rand bit [7:0] z; bit [2:0] ban = 3;
  constraint c { v != ban; v != 5; z > v; } constraint ce { e != BLACK; }
endclass
class Ra; randc bit [1:0] a[2]; constraint c { a[0] != 0; } endclass
module top;
  Ds ds = new; Dc dc = new; Dh dh = new; Dd dd = new; De de = new; Sb sb = new; Sn sn = new; Sa sa = new; Rc rc = new; Ra ra = new;
  int fails = 0, h[int], n, m, seen;
  task check(string what, bit c); if (!c) begin fails++; $display("FAILED: %s", what); end endtask
  function bit near(int got, int want); return got > want * 85 / 100 && got < want * 115 / 100; endfunction
  initial begin
    repeat (9000) begin void'(ds.randomize()); h[ds.x]++; end
    check("dist := and :/", near(h[1], 1000) && near(h[2] + h[3] + h[4], 6000) && near(h[3], 2000) && near(h[10] + h[11] + h[12] + h[13] + h[14], 1500) && !h.exists(200) && !h.exists(0));
    h.delete(); ds.w = 0; repeat (2000) begin void'(ds.randomize()); h[ds.x]++; end
    check("weight from a state variable", near(h[1], 500) && !h.exists(2) && !h.exists(3) && h[15] > 0);
    n = 0; m = 0; repeat (4000) begin void'(dc.randomize()); if (dc.m) begin n++; if (dc.x == 6) m++; check("dc range", dc.x == 5 || dc.x == 6); end else check("dc free", dc.x > 100); end
    check("dist under an implication", near(m * 4, n * 3) && n > 1000 && n < 3000);
    n = 0; repeat (2000) begin void'(dh.randomize()); check("dh hard", dh.x > 2); if (dh.x == 3) n++; end check("dist with a hard constraint", near(n, 1800));
    n = 0; repeat (2000) begin void'(dd.randomize()); if (dd.x == 0) n++; end check("dist default", near(n, 1000));
    n = 0; repeat (2000) begin void'(de.randomize()); check("de", de.x + de.y == 3 || de.x + de.y == 30); if (de.x + de.y == 3) n++; end check("dist on an expression", near(n, 1000));
    n = 0; repeat (2000) begin void'(sb.randomize()); check("sb", !sb.s || sb.d == 0); n += sb.s; end check("solve before", near(n, 1000));
    n = 0; repeat (2000) begin void'(sn.randomize()); n += sn.s; end check("without solve before the wide variable goes first", n < 50);
    n = 0; repeat (2000) begin void'(sa.randomize()); if (sa.k == 3) begin n++; check("sa", sa.q[0] == 0 && sa.q[1] == 0 && sa.q[2] == 0); end end check("solve before an array", near(n, 500));
    // randc: 제약에 맞는 값 6개를 다 지나야 같은 값이 다시 나온다. enum은 4개
    repeat (4) begin seen = 0; repeat (6) begin void'(rc.randomize()); check("rc hard", rc.v != 3 && rc.v != 5 && rc.z > rc.v); check("randc repeats within a cycle", !seen[rc.v]); seen[rc.v] = 1; end end
    repeat (5) begin seen = 0; repeat (4) begin void'(rc.randomize()); check("randc enum", rc.e != BLACK && !seen[rc.e]); seen[rc.e] = 1; end end
    rc.ban = 0; repeat (20) begin void'(rc.randomize()); check("rc new state", rc.v != 0 && rc.v != 5); end   // 제약이 바뀌어 남은 값이 없으면 새 순환을 시작한다
    rc.c.constraint_mode(0); seen = 0; repeat (64) begin void'(rc.randomize()); seen[rc.v] = 1; end check("randc without the constraint", seen[7:0] == 8'hff);
    repeat (5) begin seen = 0; repeat (3) begin void'(ra.randomize()); check("randc array", ra.a[0] != 0 && !seen[ra.a[0]]); seen[ra.a[0]] = 1; end end
    check("randomize(null) keeps the cycle", rc.randomize(null) == 1);
    $display("fails=%0d", fails);
  end
endmodule
