// 호출 사이에 상태가 바뀌는 경우: 열린 원소의 자리와 목표가 호출마다 바뀔 때, 모두 열린 합과 몇 개만 열린 합을 번갈아 풀 때, 두 객체를 번갈아 풀 때,
// rand_mode를 껐다 켤 때, 같은 시드의 재현성. 지난 호출에서 구한 퍼짐이 다음 호출에 남으면 조합이 빠지거나 답이 틀린다.
class S;
  rand int a[48]; int t; bit fixed[48];
  constraint r { foreach (a[i]) a[i] inside {[5:9]}; }
  constraint f { foreach (a[i]) if (fixed[i]) a[i] == 7; }
  constraint c { a.sum() == t; }
  function void only(int p, int q, int s); foreach (a[i]) fixed[i] = i != p && i != q; t = 46 * 7 + s; endfunction
  function bit good(); int x = 0; foreach (a[i]) begin x += a[i]; if (a[i] < 5 || a[i] > 9 || (fixed[i] && a[i] != 7)) return 0; end return x == t; endfunction
endclass
module top;
  initial begin
    S s = new, u = new; int bad = 0; bit sa[int], sb[int], sc[int]; int first[48], k;
    // 열린 자리가 호출마다 옮겨 간다: (0,47) → (5,30) → (12,13) → ...
    repeat (150) begin
      s.only(0, 47, 14); if (!s.randomize() || !s.good()) bad++; sa[s.a[0]] = 1;
      s.only(5, 30, 12); if (!s.randomize() || !s.good()) bad++; sb[s.a[5]] = 1;
      s.only(12, 13, 17); if (!s.randomize() || !s.good()) bad++; sc[s.a[12]] = 1;
    end
    $display("moving pair %s", bad || sa.size() != 5 || sb.size() != 3 || sc.size() != 2 ? "FAIL" : "PASS");
    // 모두 열린 합과 둘만 열린 합을 번갈아
    bad = 0; sa.delete(); sb.delete();
    repeat (120) begin
      foreach (s.fixed[i]) s.fixed[i] = 0; s.t = 48 * 7; if (!s.randomize() || !s.good()) bad++; sb[s.a[0]] = 1;
      s.only(0, 47, 14); if (!s.randomize() || !s.good()) bad++; sa[s.a[47]] = 1;
    end
    $display("all open and two open %s", bad || sa.size() != 5 || sb.size() != 5 ? "FAIL" : "PASS");
    // 두 객체를 번갈아(열린 자리와 목표가 서로 다르다)
    bad = 0; sa.delete(); sb.delete();
    s.only(0, 47, 14); u.only(20, 21, 11);
    repeat (150) begin
      if (!s.randomize() || !s.good()) bad++; sa[s.a[0]] = 1;
      if (!u.randomize() || !u.good()) bad++; sb[u.a[20]] = 1;
    end
    $display("two objects %s", bad || sa.size() != 5 || sb.size() != 2 ? "FAIL" : "PASS");
    // rand_mode를 끈 원소는 굳은 원소다: 켜면 다시 열린다
    bad = 0; sa.delete(); sb.delete();
    foreach (s.fixed[i]) s.fixed[i] = i != 0 && i != 24 && i != 47; s.t = 45 * 7 + 21;
    s.a[24] = 9; s.a[24].rand_mode(0);
    repeat (100) begin if (!s.randomize() || !s.good() || s.a[24] != 9) bad++; sa[s.a[0]] = 1; end   // 남은 둘의 합 12: 5, 6, 7
    s.a[24].rand_mode(1);
    repeat (300) begin if (!s.randomize() || !s.good()) bad++; sb[s.a[24]] = 1; end
    $display("rand_mode off and on %s", bad || sa.size() != 3 || sb.size() != 5 ? "FAIL" : "PASS");
    // 목표만 바뀐다: 해가 하나인 합에서 다섯인 합으로, 다시 하나로
    bad = 0; sa.delete();
    s.only(3, 44, 10); repeat (5) if (!s.randomize() || !s.good() || s.a[3] != 5) bad++;
    s.t = 46 * 7 + 14; repeat (150) begin if (!s.randomize() || !s.good()) bad++; sa[s.a[3]] = 1; end
    s.t = 46 * 7 + 18; repeat (5) if (!s.randomize() || !s.good() || s.a[44] != 9) bad++;
    $display("target moves %s", bad || sa.size() != 5 ? "FAIL" : "PASS");
    // 같은 시드는 같은 답
    bad = 0; s.only(0, 47, 14); k = 0;
    s.srandom(77); repeat (6) begin void'(s.randomize()); first[k++] = s.a[0]; end
    s.srandom(77); k = 0; repeat (6) begin void'(s.randomize()); if (first[k++] != s.a[0]) bad++; end
    $display("same seed %s", bad ? "FAIL" : "PASS");
  end
endmodule
