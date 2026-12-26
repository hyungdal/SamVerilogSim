// solve-before가 있는 큰 합에서 호출 사이에 상태가 바뀌는 경우(세션 40): 호출마다 달라지는 상태 한계, rand_mode(0)로 상태가 된 앞쪽 변수와 다시 켠 뒤,
// rand_mode(0)로 굳힌 원소, 순서가 든 제약 블록을 constraint_mode로 끄고 켜기, 바뀌는 배열 크기(32개 앞뒤), 번갈아 푸는 두 객체, 같은 시드의 재현성.
class C;
  rand bit [7:0] a[]; rand bit [1:0] m; rand int t; int base = 0;
  constraint s { a.sum() with (int'(item)) == t; t inside {[base:base + 3000]}; }
  constraint o { m == 0 -> t < base + 500; m == 3 -> t > base + 2500; solve m before t; solve t before a; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
  function int ok(); return sum() == t && t >= base && t <= base + 3000; endfunction
  function int ord(); return !(m == 0 && t >= base + 500) && !(m == 3 && t <= base + 2500); endfunction
endclass
module top;
  initial begin
    C c, d; int bad, seen[int], keep[4], v1, v2;
    c = new; c.a = new[400]; bad = 0;
    for (int b = 0; b <= 90000; b += 15000) begin c.base = b; repeat (2) if (!c.randomize() || !c.ok() || !c.ord()) bad++; end
    $display("moving state bound %s", bad ? "FAIL" : "PASS");

    bad = 0; c.base = 20000; c.m = 0; c.m.rand_mode(0);
    repeat (4) if (!c.randomize() || !c.ok() || c.m != 0 || c.t >= 20500) bad++;
    c.m = 3; repeat (4) if (!c.randomize() || !c.ok() || c.m != 3 || c.t <= 22500) bad++;
    $display("head turned into state %s", bad ? "FAIL" : "PASS");
    c.m.rand_mode(1); bad = 0; seen.delete();
    repeat (16) begin if (!c.randomize() || !c.ok() || !c.ord()) bad++; seen[c.m] = 1; end
    $display("head random again %s", !bad && seen.num() >= 3 ? "PASS" : "FAIL");

    bad = 0; for (int i = 0; i < 4; i++) begin c.a[i * 100] = 200 + i; keep[i] = 200 + i; c.a[i * 100].rand_mode(0); end
    repeat (4) begin if (!c.randomize() || !c.ok() || !c.ord()) bad++; for (int i = 0; i < 4; i++) if (c.a[i * 100] != keep[i]) bad++; end
    for (int i = 0; i < 4; i++) c.a[i * 100].rand_mode(1);
    $display("frozen elements %s", bad ? "FAIL" : "PASS");

    bad = 0; c.o.constraint_mode(0); seen.delete();
    repeat (4) begin if (!c.randomize() || !c.ok()) bad++; end
    c.o.constraint_mode(1); repeat (4) if (!c.randomize() || !c.ok() || !c.ord()) bad++;
    $display("ordering block off and on %s", bad ? "FAIL" : "PASS");

    bad = 0; c.base = 500;
    foreach (keep[i]) begin c.a = new[31 + i]; repeat (2) if (!c.randomize() || !c.ok() || !c.ord() || c.a.size() != 31 + i) bad++; end
    c.a = new[700]; repeat (2) if (!c.randomize() || !c.ok() || !c.ord()) bad++;
    $display("changing array size %s", bad ? "FAIL" : "PASS");

    d = new; d.a = new[300]; d.base = 30000; c.a = new[300]; c.base = 1000; bad = 0;
    repeat (4) begin if (!c.randomize() || !c.ok() || !c.ord()) bad++; if (!d.randomize() || !d.ok() || !d.ord()) bad++; end
    $display("two objects in turn %s", bad ? "FAIL" : "PASS");

    bad = 0; c.srandom(77); void'(c.randomize()); v1 = c.t; v2 = c.a[150]; keep[0] = c.m; void'(c.randomize());
    c.srandom(77); void'(c.randomize()); if (c.t != v1 || c.a[150] != v2 || c.m != keep[0] || !c.ok()) bad++;
    $display("same seed, same answer %s", bad ? "FAIL" : "PASS");
  end
endmodule
