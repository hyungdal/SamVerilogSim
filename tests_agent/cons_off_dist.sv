// 좁힌 회로가 해를 버리지 않는지: 큰 합에서 두세 원소만 남기고 나머지를 상태로 굳힌 뒤 여러 번 풀어, 남은 원소가 가질 수 있는 조합이 모두 나오는지 본다.
// 남기는 둘은 트리에서 한 마디 아래의 이웃(2k, 2k+1)이다: 서로 다른 가지에 있는 둘은 마디 값을 가운데로 몰아 뽑는 탓에 고치기 전에도 끝의 조합이 나오지 않는다(TASKS.md 세션 31).
// 범위가 양수에서 시작하는 것, 음수뿐인 것, 0을 걸친 것(견주는 폭의 부호 비트가 바뀌는 자리), 2의 거듭제곱에 걸친 것(15~17, -17~-15)을 본다.
class D #(int LO = 5, int HI = 9);
  rand int a[48]; int t; int fixv[48]; bit fixed[48];
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  constraint f { foreach (a[i]) if (fixed[i]) a[i] == fixv[i]; }
  constraint c { a.sum() == t; }
  // 원소 p, q만 남기고 굳힌다. 둘의 합이 s가 되게 하고 n번 풀어, 나온 (a[p], a[q])의 가짓수를 돌려준다(틀린 답이 있으면 -1)
  function int pairs(int p, int q, int s, int n);
    bit seen[int]; int base = 0;
    foreach (a[i]) begin fixed[i] = i != p && i != q; fixv[i] = LO + (i * 7) % (HI - LO + 1); if (fixed[i]) base += fixv[i]; end
    t = base + s;
    repeat (n) begin
      int x = 0;
      if (!randomize()) return -1;
      foreach (a[i]) begin x += a[i]; if (a[i] < LO || a[i] > HI || (fixed[i] && a[i] != fixv[i])) return -1; end
      if (x != t) return -1;
      seen[a[p]] = 1;
    end
    return seen.size();
  endfunction
endclass
module top;
  initial begin
    D #(5, 9) p; D #(-9, -5) m; D #(-2, 2) z; D #(15, 17) w; D #(-17, -15) v; int bad;
    p = new; bad = 0;
    if (p.pairs(0, 1, 14, 150) != 5) bad++;     // (5,9) (6,8) (7,7) (8,6) (9,5)
    if (p.pairs(46, 47, 14, 150) != 5) bad++;   // 맨 뒤의 이웃
    if (p.pairs(0, 47, 10, 20) != 1) bad++;     // 맨 앞과 맨 뒤(뿌리의 두 가지에 나뉜다): 둘 다 5
    if (p.pairs(0, 47, 18, 20) != 1) bad++;
    if (p.pairs(22, 23, 12, 120) != 3) bad++;   // 가운데의 이웃: (5,7) (6,6) (7,5)
    if (p.pairs(10, 30, 10, 20) != 1) bad++;    // 둘 다 5
    if (p.pairs(10, 30, 18, 20) != 1) bad++;    // 둘 다 9
    $display("positive offset keeps all %s", bad ? "FAIL" : "PASS");
    m = new; bad = 0;
    if (m.pairs(0, 1, -14, 150) != 5) bad++;
    if (m.pairs(4, 5, -16, 120) != 3) bad++;   // (-9,-7) (-8,-8) (-7,-9)
    if (m.pairs(46, 47, -11, 100) != 2) bad++;  // (-6,-5) (-5,-6)
    $display("negative keeps all %s", bad ? "FAIL" : "PASS");
    z = new; bad = 0;
    if (z.pairs(0, 1, 0, 150) != 5) bad++;      // (-2,2) ... (2,-2): 0을 넘는다
    if (z.pairs(22, 23, 0, 150) != 5) bad++;
    if (z.pairs(0, 47, -4, 20) != 1) bad++;     // 둘 다 -2
    if (z.pairs(0, 47, 4, 20) != 1) bad++;
    if (z.pairs(32, 33, -3, 100) != 2) bad++;   // (-2,-1) (-1,-2)
    if (z.pairs(32, 33, 1, 150) != 4) bad++;    // (-1,2) (0,1) (1,0) (2,-1)
    $display("across zero keeps all %s", bad ? "FAIL" : "PASS");
    w = new; v = new; bad = 0;
    if (w.pairs(0, 1, 32, 100) != 3) bad++;     // (15,17) (16,16) (17,15): 16에서 윗자리가 바뀐다
    if (w.pairs(14, 15, 31, 100) != 2) bad++;
    if (v.pairs(0, 1, -32, 100) != 3) bad++;
    if (v.pairs(14, 15, -33, 100) != 2) bad++;
    $display("across a power of two keeps all %s", bad ? "FAIL" : "PASS");
  end
endmodule
