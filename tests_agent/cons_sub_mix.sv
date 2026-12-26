// 뺄셈이 낀 긴 식과 다른 기능의 조합(세션 48): 같은 배열 앞쪽의 sum(), 원소 사이의 순서와 unique, soft(지킬 수 없는 soft는 버린다), dist, solve-before, 제약 안의 함수 호출,
// 난수 조건 아래의 식(`m -> …`, `if … else`), randc 변수가 낀 식, `randomize() with`의 식, foreach로 건 짧은 식 여러 개, 한 배열에 걸린 두 식.
`define P(i) a[i] - a[i+1] + a[i+2] - a[i+3]
`define P16(i) `P(i) + `P(i+4) + `P(i+8) + `P(i+12)
`define ALT `P16(0) + `P16(16) + `P16(32) + `P16(48)
`define HALF `P16(0) + `P16(16) - a[32] - a[33] - a[34] - a[35]
class X #(int M = 0);
  rand int a[64]; rand bit m; randc bit [3:0] rc; rand int z; int t, s;
  function int halve(int v); return v / 2; endfunction
  function int head(); int v = 0; for (int i = 0; i < 8; i++) v += a[i]; return v; endfunction
  constraint r { foreach (a[i]) a[i] inside {[0:20]}; z inside {[-30:30]}; }
  constraint e {
    if (M == 0) { `ALT == t; a.sum() with (item.index < 8 ? item : 0) == s; }
    if (M == 1) { `ALT == t; a[0] < a[1]; a[1] < a[2]; a[2] < a[3]; unique {a[8], a[9], a[10], a[11], a[12]}; }
    if (M == 2) { `ALT == t; soft a[0] == 20; soft a[1] == 3; soft `ALT == 999; }
    if (M == 3) { `ALT == t; a[1] dist {0 := 1, 20 := 1}; solve a[0] before a[2]; }
    if (M == 4) { `ALT == t; a[2] == halve(a[3]); }
    if (M == 5) { m -> `ALT == t; !m -> `ALT == -t; }
    if (M == 9) { `ALT == t; if (a[0] > 10) `HALF == 5; else `HALF == -5; }
    if (M == 6) { rc - a[0] + a[1] - a[2] + a[3] - a[4] + z - a[5] == t; }
    if (M == 7) { foreach (a[i]) if (i % 4 == 3) a[i] - a[i-1] + a[i-2] - a[i-3] == t; }
    if (M == 8) { `ALT == t; `HALF == s; }
  }
  function int alt(int n = 64); int v = 0; for (int i = 0; i < n; i++) v += i % 2 ? -a[i] : a[i]; return v; endfunction
  function int half(); return alt(32) - a[32] - a[33] - a[34] - a[35]; endfunction
  function int inr(); foreach (a[i]) if (a[i] < 0 || a[i] > 20) return 0; return 1; endfunction
endclass
module top;
  X #(0) x0 = new; X #(1) x1 = new; X #(2) x2 = new; X #(3) x3 = new; X #(4) x4 = new; X #(5) x5 = new; X #(6) x6 = new; X #(7) x7 = new; X #(8) x8 = new; X #(9) x9 = new; X #(10) x10 = new;
  int bad, n0, n20, nm, seen[int];
  initial begin
    bad = 0; x0.t = 40; x0.s = 60; repeat (3) if (!x0.randomize() || !x0.inr() || x0.alt() != 40 || x0.head() != 60) bad++;
    x0.t = -41; x0.s = 155; repeat (3) if (!x0.randomize() || !x0.inr() || x0.alt() != -41 || x0.head() != 155) bad++;
    x0.t = 640; x0.s = 81; if (x0.randomize()) bad++;   // 차가 640이면 앞의 여덟은 20, 0, 20, 0, …이라 합은 80뿐이다
    x0.s = 80; if (!x0.randomize() || x0.alt() != 640) bad++;
    $display("with the sum of the same array %s", bad ? "FAIL" : "PASS");
    bad = 0; x1.t = 25;
    repeat (4) begin
      if (!x1.randomize() || !x1.inr() || x1.alt() != 25 || !(x1.a[0] < x1.a[1] && x1.a[1] < x1.a[2] && x1.a[2] < x1.a[3])) bad++;
      for (int i = 8; i < 13; i++) for (int j = i + 1; j < 13; j++) if (x1.a[i] == x1.a[j]) bad++;
    end
    $display("with an ordering chain and unique %s", bad ? "FAIL" : "PASS");
    bad = 0; x2.t = 10; repeat (3) if (!x2.randomize() || !x2.inr() || x2.alt() != 10 || x2.a[0] != 20 || x2.a[1] != 3) bad++;
    x2.t = -640; if (!x2.randomize() || x2.alt() != -640 || x2.a[0] != 0 || x2.a[1] != 20) bad++;   // 답이 하나라 soft 둘은 버려진다
    $display("with soft %s", bad ? "FAIL" : "PASS");
    bad = 0; x3.t = 7; n0 = 0; n20 = 0;
    repeat (40) begin if (!x3.randomize() || !x3.inr() || x3.alt() != 7) bad++; n0 += x3.a[1] == 0; n20 += x3.a[1] == 20; seen[x3.a[0]]++; end
    if (n0 + n20 != 40 || n0 < 8 || n20 < 8) bad++;
    if (seen.size() < 12) bad++;   // solve a[0] before a[2]: a[0]은 0~20에서 고르다
    $display("with dist and solve-before %s", bad ? "FAIL" : "PASS");
    bad = 0; x4.t = -12; repeat (4) if (!x4.randomize() || !x4.inr() || x4.alt() != -12 || x4.a[2] != x4.a[3] / 2) bad++;
    $display("with a function call %s", bad ? "FAIL" : "PASS");
    bad = 0; x5.t = 30; nm = 0;
    repeat (24) begin if (!x5.randomize() || !x5.inr() || x5.alt() != (x5.m ? 30 : -30)) bad++; nm += x5.m; end
    if (nm == 0 || nm == 24) bad++;   // 두 갈래가 모두 나온다
    x9.t = 30; nm = 0;
    repeat (24) begin if (!x9.randomize() || !x9.inr() || x9.alt() != 30 || x9.half() != (x9.a[0] > 10 ? 5 : -5)) bad++; nm += x9.a[0] > 10; end
    if (nm == 0 || nm == 24) bad++;
    $display("under random conditions %s", bad ? "FAIL" : "PASS");
    bad = 0; x6.t = -20; seen.delete();
    repeat (16) begin
      if (!x6.randomize() || x6.rc - x6.a[0] + x6.a[1] - x6.a[2] + x6.a[3] - x6.a[4] + x6.z - x6.a[5] != -20) bad++;
      seen[x6.rc]++;
    end
    if (seen.size() != 16) bad++;   // randc: 16번에 모든 값이 한 번씩
    $display("a randc variable among the terms %s", bad ? "FAIL" : "PASS");
    bad = 0; x7.t = 9;
    repeat (3) begin if (!x7.randomize() || !x7.inr()) bad++; for (int i = 3; i < 64; i += 4) if (x7.a[i] - x7.a[i-1] + x7.a[i-2] - x7.a[i-3] != 9) bad++; end
    $display("many short expressions from foreach %s", bad ? "FAIL" : "PASS");
    bad = 0; x8.t = 16; x8.s = -30; repeat (3) if (!x8.randomize() || !x8.inr() || x8.alt() != 16 || x8.half() != -30) bad++;
    x8.t = -100; x8.s = 44; repeat (3) if (!x8.randomize() || !x8.inr() || x8.alt() != -100 || x8.half() != 44) bad++;
    $display("two expressions over one array %s", bad ? "FAIL" : "PASS");
    bad = 0; repeat (3) if (!x10.randomize() with { `ALT == 77; a[63] == 1; } || !x10.inr() || x10.alt() != 77 || x10.a[63] != 1) bad++;
    if (x10.randomize() with { `ALT == 641; }) bad++;
    $display("in randomize() with %s", bad ? "FAIL" : "PASS");
  end
endmodule
