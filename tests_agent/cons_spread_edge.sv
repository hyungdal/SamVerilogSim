// 경계: 열린 원소가 몇 개뿐인 큰 합에서 합이 구간의 끝이거나 끝에서 한 칸일 때, 값이 둘뿐인 원소, 이 풀이를 쓰기 시작하는 항 수(32)의 앞뒤,
// 음수 범위와 0을 걸친 범위, 열린 원소가 트리 가운데의 경계(23/24, 31/32)에 있을 때. 조합의 수가 손으로 센 것과 같아야 한다.
class E #(int N = 48, int LO = 5, int HI = 9);
  rand int a[N]; int t; bit fixed[N]; int fixv[N];
  constraint r { foreach (a[i]) a[i] inside {[LO:HI]}; }
  constraint f { foreach (a[i]) if (fixed[i]) a[i] == fixv[i]; }
  constraint c { a.sum() == t; }
  // open의 원소만 열고 그 합이 s가 되게 해서 n번 푼다. 나온 조합의 가짓수(틀린 답이 있으면 -1)
  function int combos(int open[], int s, int n);
    bit seen[string]; int x;
    foreach (a[i]) begin fixed[i] = 1; fixv[i] = LO + (i * 3) % (HI - LO + 1); end
    foreach (open[k]) fixed[open[k]] = 0;
    t = s; foreach (a[i]) if (fixed[i]) t += fixv[i];
    repeat (n) begin
      string key = "";
      if (!randomize()) return -1;
      x = 0; foreach (a[i]) begin x += a[i]; if (a[i] < LO || a[i] > HI || (fixed[i] && a[i] != fixv[i])) return -1; end
      if (x != t) return -1;
      foreach (open[k]) key = {key, $sformatf("%0d,", a[open[k]])};
      seen[key] = 1;
    end
    return seen.size();
  endfunction
endclass
module top;
  initial begin
    E #(48, 5, 9) p = new; E #(48, 0, 1) b = new; E #(32, 5, 9) n32 = new; E #(33, 5, 9) n33 = new; E #(31, 5, 9) n31 = new;
    E #(48, -9, -5) m = new; E #(48, -2, 2) z = new; int bad = 0;
    if (p.combos('{0, 47}, 10, 20) != 1) bad++;    // 가장 작은 합: 둘 다 5
    if (p.combos('{0, 47}, 18, 20) != 1) bad++;    // 가장 큰 합
    if (p.combos('{0, 47}, 11, 80) != 2) bad++;    // 끝에서 한 칸: (5,6) (6,5)
    if (p.combos('{0, 47}, 17, 80) != 2) bad++;
    if (p.combos('{5, 29, 44}, 16, 150) != 3) bad++;   // (5,5,6)의 순열
    if (p.combos('{5, 29, 44}, 26, 150) != 3) bad++;   // (9,9,8)의 순열
    $display("ends of the range %s", bad ? "FAIL" : "PASS");
    bad = 0;
    if (b.combos('{0, 13, 26, 47}, 2, 200) != 6) bad++;   // 0과 1뿐인 넷에서 둘이 1: 6가지
    if (b.combos('{0, 47}, 1, 60) != 2) bad++;
    if (b.combos('{1, 12, 23, 34, 45}, 1, 200) != 5) bad++;
    $display("two-valued elements %s", bad ? "FAIL" : "PASS");
    bad = 0;
    if (p.combos('{23, 24}, 14, 150) != 5) bad++;
    if (p.combos('{31, 32}, 14, 150) != 5) bad++;
    if (p.combos('{15, 16}, 14, 150) != 5) bad++;
    $display("subtree borders %s", bad ? "FAIL" : "PASS");
    bad = 0;
    if (n32.combos('{0, 31}, 14, 150) != 5) bad++;
    if (n33.combos('{0, 32}, 14, 150) != 5) bad++;   // 혼자 올라가는 마지막 원소
    if (n33.combos('{16, 32}, 14, 150) != 5) bad++;
    if (n31.combos('{0, 30}, 14, 150) != 5) bad++;   // 31개는 이 풀이를 쓰지 않는다
    $display("31, 32, 33 terms %s", bad ? "FAIL" : "PASS");
    bad = 0;
    if (m.combos('{0, 47}, -14, 150) != 5) bad++;
    if (m.combos('{9, 38}, -17, 80) != 2) bad++;
    if (z.combos('{0, 47}, 0, 150) != 5) bad++;      // (-2,2) ... (2,-2)
    if (z.combos('{0, 47}, -3, 80) != 2) bad++;
    if (z.combos('{4, 21, 43}, 0, 800) != 19) bad++;
    $display("negative and across zero %s", bad ? "FAIL" : "PASS");
  end
endmodule
