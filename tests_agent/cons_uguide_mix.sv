// 셈으로 뽑는 unique와 합에 다른 제약이 함께 걸린 경우: 뽑은 값이 그대로는 답이 아니어서 풀이기가 고치거나 원소를 하나씩 고른다.
// 8비트 60개, 가장 작은 합 + 150. 원소 하나를 먼 값으로 고정, 원소끼리의 순서, soft, 절반의 원소에 좁은 범위(그 절반은 0~29의 순열이 된다),
// 다른 난수 변수와의 견주기, dist(6비트 40개에서 두 값이 다 나오는지), dist와 solve-before, randomize() with. 고치기 전 빌드는 30초 안에 끝나지 않는다.
class M;
  rand bit [7:0] a[60]; rand bit [7:0] y; int k = 1770 + 150;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  constraint cso { soft a[1] == 7; }
  constraint chf { foreach (a[i]) if (i < 30) a[i] < 30; }
  constraint cy { y > a[2]; y < a[9]; }
  constraint cd { a[5] dist {3 := 1, 90 := 1}; }
  constraint cb { solve y before a[5]; }
  function new(); cso.constraint_mode(0); chf.constraint_mode(0); cy.constraint_mode(0); cd.constraint_mode(0); cb.constraint_mode(0); endfunction
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
endclass
class D;
  rand bit [5:0] a[40]; int k = 780 + 20;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  constraint cd { a[5] dist {3 := 1, 30 := 1}; }
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
endclass
module top;
  initial begin
    M m; D d; int bad, lo, hi;
    m = new; bad = 0;
    repeat (2) if (!m.randomize() with { a[0] == 200; } || !m.ok() || m.a[0] != 200) bad++;
    $display("one element pinned far away %s", bad ? "FAIL" : "PASS"); bad = 0;
    if (!m.randomize() with { a[3] < a[4]; a[10] > 60; a[11] == a[12] + 1; } || !m.ok() || m.a[3] >= m.a[4] || m.a[10] <= 60 || m.a[11] != m.a[12] + 1) bad++;
    $display("order between elements %s", bad ? "FAIL" : "PASS"); bad = 0;
    m.cso.constraint_mode(1);
    if (!m.randomize() || !m.ok() || m.a[1] != 7) bad++;
    if (!m.randomize() with { a[1] > 100; } || !m.ok() || m.a[1] <= 100) bad++;
    $display("soft %s", bad ? "FAIL" : "PASS"); bad = 0;
    m.cso.constraint_mode(0); m.chf.constraint_mode(1);
    begin
      if (!m.randomize() || !m.ok()) bad++;
      foreach (m.a[i]) if ((i < 30) != (m.a[i] < 30)) bad++;
    end
    $display("half of the elements in a narrow range %s", bad ? "FAIL" : "PASS"); bad = 0;
    m.chf.constraint_mode(0); m.cy.constraint_mode(1);
    if (!m.randomize() || !m.ok() || m.y <= m.a[2] || m.y >= m.a[9]) bad++;
    $display("another random variable %s", bad ? "FAIL" : "PASS"); bad = 0;
    d = new; lo = 0; hi = 0;
    repeat (24) begin
      if (!d.randomize() || !d.ok()) bad++;
      if (d.a[5] == 3) lo++; else if (d.a[5] == 30) hi++; else bad++;
    end
    if (lo == 0 || hi == 0) bad++;
    $display("dist %s", bad ? "FAIL" : "PASS"); bad = 0;
    m.cd.constraint_mode(1); m.cb.constraint_mode(1);
    begin
      if (!m.randomize() || !m.ok() || m.y <= m.a[2] || m.y >= m.a[9]) bad++;
      if (m.a[5] != 3 && m.a[5] != 90) bad++;
    end
    $display("dist and solve-before %s", bad ? "FAIL" : "PASS");
  end
endmodule
