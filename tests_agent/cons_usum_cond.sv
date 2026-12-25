// 조건 아래의 unique와 합: 정렬된 쪽의 제약은 unique가 참일 때만 걸려야 한다.
// 상태 조건과 난수 조건의 if, 함의, if-else, unique가 거짓이어야만 풀리는 합(가장 작은 합보다 작다), 합 쪽이 조건 아래인 경우.
// 작은 배열은 어려워지지 않아 정렬된 쪽이 켜지지 않으므로, 마지막 경우는 빠듯한 합이 걸린 다른 배열을 함께 둬서 켜지게 한다.
class C;
  rand bit [3:0] a[6]; rand bit en; rand bit [1:0] m; int k; bit st;
  constraint by_state { if (st) unique {a}; }
  constraint by_rand { if (en) unique {a}; }
  constraint by_impl { (m == 2) -> unique {a}; }
  constraint either { if (m[0]) unique {a}; else a[0] == a[1]; }
  constraint s { a.sum() with (int'(item)) == k; }
  constraint cs { en -> a.sum() with (int'(item)) == k; }
  constraint u { unique {a}; }
  function int total(); int t; t = 0; foreach (a[i]) t += a[i]; return t; endfunction
  function bit distinct(); foreach (a[i]) foreach (a[j]) if (i < j && a[i] == a[j]) return 0; return 1; endfunction
  function void only(string n1, string n2 = "");
    by_state.constraint_mode(n1 == "by_state" || n2 == "by_state"); by_rand.constraint_mode(n1 == "by_rand" || n2 == "by_rand");
    by_impl.constraint_mode(n1 == "by_impl" || n2 == "by_impl"); either.constraint_mode(n1 == "either" || n2 == "either");
    s.constraint_mode(n1 == "s" || n2 == "s"); cs.constraint_mode(n1 == "cs" || n2 == "cs"); u.constraint_mode(n1 == "u" || n2 == "u");
  endfunction
endclass
class Pair;   // a의 빠듯한 합 때문에 정렬된 쪽이 켜진 채로, b의 unique는 거짓이어야 풀린다(b의 가장 작은 합은 0+…+19 = 190)
  rand bit [6:0] a[60]; rand bit [5:0] b[20]; rand bit en; bit st; int kb;
  constraint ua { unique {a}; }
  constraint sa { a.sum() with (int'(item)) == 1770 + 10; }
  constraint ub { if (en) unique {b}; }
  constraint vb { st -> unique {b}; }
  constraint sb { b.sum() with (int'(item)) == kb; }
  function bit ok(output bit bu);
    int ta, tb; ta = 0; tb = 0; bu = 1;
    foreach (a[i]) begin ta += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    foreach (b[i]) begin tb += b[i]; foreach (b[j]) if (i < j && b[i] == b[j]) bu = 0; end
    return ta == 1780 && tb == kb;
  endfunction
endclass
module top;
  initial begin
    C c; int bad, on, off;
    c = new; bad = 0;
    c.only("by_state", "s");
    c.st = 1; c.k = 15; if (!c.randomize() || c.total() != 15 || !c.distinct()) bad++;
    c.k = 14; if (c.randomize()) bad++;                                         // 0+1+…+5 = 15보다 작다
    c.st = 0; c.k = 14; if (!c.randomize() || c.total() != 14) bad++;           // unique가 꺼지면 풀린다
    c.k = 3; repeat (3) if (!c.randomize() || c.total() != 3 || c.distinct()) bad++;   // 여섯 값의 합 3: 같은 값이 있어야 한다
    c.k = 0; if (!c.randomize() || c.total() != 0) bad++;
    c.k = 90; if (!c.randomize() || c.total() != 90) bad++;                     // 모두 15
    c.st = 1; if (c.randomize()) bad++;
    c.k = 75; if (!c.randomize() || c.total() != 75 || !c.distinct()) bad++;    // 10+…+15
    $display("state condition %s", bad ? "FAIL" : "PASS");

    bad = 0; on = 0; off = 0; c.only("by_rand", "s");
    c.k = 14; repeat (3) if (!c.randomize() || c.total() != 14 || c.en) bad++;  // en이 0이어야만 풀린다
    c.k = 4; repeat (3) if (!c.randomize() || c.total() != 4 || c.en) bad++;
    c.k = 40; repeat (30) begin if (!c.randomize() || c.total() != 40 || (c.en && !c.distinct())) bad++; if (c.en) on++; else off++; end
    if (!on || !off) bad++;                                                     // 양쪽이 다 나온다
    if (!c.randomize() with { en == 1; } || c.total() != 40 || !c.distinct()) bad++;
    c.k = 15; if (!c.randomize() with { en == 1; } || c.total() != 15 || !c.distinct()) bad++;
    c.k = 14; if (c.randomize() with { en == 1; }) bad++;
    $display("random condition %s", bad ? "FAIL" : "PASS");

    bad = 0; c.only("by_impl", "s");
    c.k = 10; repeat (6) if (!c.randomize() || c.total() != 10 || c.m == 2) bad++;
    c.k = 16; repeat (10) if (!c.randomize() || c.total() != 16 || (c.m == 2 && !c.distinct())) bad++;
    if (!c.randomize() with { m == 2; } || c.total() != 16 || !c.distinct()) bad++;
    $display("implication %s", bad ? "FAIL" : "PASS");

    bad = 0; c.only("either", "s");
    c.k = 15; repeat (8) if (!c.randomize() || c.total() != 15 || (c.m[0] ? !c.distinct() : c.a[0] != c.a[1])) bad++;
    c.k = 2; repeat (4) if (!c.randomize() || c.total() != 2 || c.m[0] || c.a[0] != c.a[1]) bad++;
    c.k = 75; repeat (4) if (!c.randomize() || c.total() != 75 || (c.m[0] ? !c.distinct() : c.a[0] != c.a[1])) bad++;
    $display("if-else %s", bad ? "FAIL" : "PASS");

    bad = 0; on = 0; off = 0; c.only("u", "cs");                                // unique는 늘 걸리고 합은 en일 때만
    c.k = 14; repeat (4) if (!c.randomize() || !c.distinct() || c.en) bad++;
    c.k = 17; repeat (10) if (!c.randomize() || !c.distinct() || (c.en && c.total() != 17)) bad++;
    repeat (3) if (!c.randomize() with { en; } || !c.distinct() || !c.en || c.total() != 17) bad++;
    c.k = 14; if (c.randomize() with { en; }) bad++;
    $display("conditional sum %s", bad ? "FAIL" : "PASS");

    begin
      Pair p; bit bu; p = new; bad = 0;
      p.st = 0; p.kb = 189; if (!p.randomize() || !p.ok(bu) || bu || p.en) bad++;      // en이 0이고 b에 같은 값이 있어야 한다
      p.kb = 40; if (!p.randomize() || !p.ok(bu) || bu || p.en) bad++;
      p.kb = 195; if (!p.randomize() with { en; } || !p.ok(bu) || !bu) bad++;
      p.st = 1; p.kb = 190; if (!p.randomize() || !p.ok(bu) || !bu) bad++;
      p.kb = 189; if (p.randomize()) bad++;
      $display("another array keeps the sorted view on %s", bad ? "FAIL" : "PASS");
    end
  end
endmodule
