// 실패와 거부: 몇 원소만 열린 큰 합에서 열린 원소로는 닿지 못하는 목표(바로 밖 한 칸), 열린 원소의 홀짝이 맞지 않는 목표, `randomize() with`로 더한 모순,
// x인 목표. 실패하면 0을 돌려주고 값은 그대로 남으며, 풀 수 있게 바꾸면 다시 모든 조합이 나온다.
class F;
  rand int a[48]; int t; bit fixed[48]; bit even;
  constraint r { foreach (a[i]) a[i] inside {[5:9]}; }
  constraint f { foreach (a[i]) if (fixed[i]) a[i] == 7; }
  constraint e { if (even) foreach (a[i]) if (!fixed[i]) a[i] % 2 == 0; }
  constraint c { a.sum() == t; }
  function void only(int p, int q, int s); foreach (a[i]) fixed[i] = i != p && i != q; t = 46 * 7 + s; endfunction
  function int kinds(int p, int n); bit seen[int]; repeat (n) begin int x = 0; if (!randomize()) return -1; foreach (a[i]) x += a[i]; if (x != t) return -1; seen[a[p]] = 1; end return seen.size(); endfunction
endclass
module top;
  initial begin
    F f = new; int bad = 0, keep[48];
    f.only(0, 47, 14); if (f.kinds(0, 150) != 5) bad++;
    keep = f.a;
    f.only(0, 47, 19); if (f.randomize()) bad++;   // 둘의 합은 18까지
    if (f.a != keep) bad++;
    f.only(0, 47, 9); if (f.randomize()) bad++;    // 10부터
    if (f.a != keep) bad++;
    $display("just outside %s", bad ? "FAIL" : "PASS");
    bad = 0;
    f.only(0, 47, 18); if (f.kinds(0, 10) != 1) bad++;
    f.only(0, 47, 14); if (f.kinds(0, 150) != 5) bad++;
    $display("recovers %s", bad ? "FAIL" : "PASS");
    bad = 0; f.even = 1;
    f.only(0, 47, 13); if (f.randomize()) bad++;         // 짝수 둘의 합은 홀수가 못 된다
    f.only(0, 47, 14); if (f.kinds(0, 100) != 2) bad++;   // (6,8) (8,6)
    f.only(0, 47, 16); if (f.kinds(0, 20) != 1) bad++;    // (8,8)
    f.only(0, 47, 18); if (f.randomize()) bad++;         // 9는 짝수가 아니다
    f.even = 0;
    $display("parity %s", bad ? "FAIL" : "PASS");
    bad = 0; f.only(0, 47, 14); void'(f.randomize()); keep = f.a;
    if (f.randomize() with { a[0] == 5; a[47] == 8; }) bad++;
    if (f.randomize() with { a[0] > a[47]; a[0] < 7; }) bad++;
    if (f.a != keep) bad++;
    if (!f.randomize() with { a[0] == 5; } || f.a[47] != 9) bad++;
    if (!f.randomize() with { a[0] > a[47]; a[47] > 5; } || f.a[0] != 8) bad++;
    $display("with %s", bad ? "FAIL" : "PASS");
    bad = 0; keep = f.a;
    f.t = 'x; if (f.randomize()) bad++;
    if (f.a != keep) bad++;
    f.only(10, 30, 14); if (f.kinds(10, 150) != 5) bad++;
    $display("x target %s", bad ? "FAIL" : "PASS");
  end
endmodule
