// 큰 합에서 대부분의 원소가 굳어 있고 몇 원소만 열려 있을 때, 열린 원소가 트리의 서로 다른 가지에 있어도 가능한 조합이 모두 나오는지 본다(기본 동작).
// 마디 값을 뽑는 퍼짐을 굳은 원소까지 세어 정하던 때에는 가운데 조합만 나왔다(a[0], a[47]의 합 14에서 (7,7)과 그 이웃뿐. TASKS.md 세션 32).
class D;
  rand int a[48]; int t; int lo[48], hi[48];
  constraint r { foreach (a[i]) a[i] inside {[lo[i]:hi[i]]}; }
  constraint c { a.sum() == t; }
  function void close(); foreach (a[i]) begin lo[i] = 5 + (i * 7) % 5; hi[i] = lo[i]; end endfunction
  function void open(int i); lo[i] = 5; hi[i] = 9; endfunction
  function bit good(); int s = 0; foreach (a[i]) begin s += a[i]; if (a[i] < lo[i] || a[i] > hi[i]) return 0; end return s == t; endfunction
  // 원소 p, q만 5~9로 열고 둘의 합이 s가 되게 해서 n번 푼다. 나온 (a[p], a[q])의 가짓수(틀린 답이 있으면 -1)
  function int pairs(int p, int q, int s, int n);
    bit seen[int]; close(); open(p); open(q); t = s; foreach (a[i]) if (i != p && i != q) t += lo[i];
    repeat (n) begin if (!randomize() || !good()) return -1; seen[a[p] * 100 + a[q]] = 1; end
    return seen.size();
  endfunction
  function int triples(int p, int q, int u, int s, int n);
    bit seen[int]; close(); open(p); open(q); open(u); t = s; foreach (a[i]) if (i != p && i != q && i != u) t += lo[i];
    repeat (n) begin if (!randomize() || !good()) return -1; seen[a[p] * 10000 + a[q] * 100 + a[u]] = 1; end
    return seen.size();
  endfunction
endclass
module top;
  initial begin
    D d = new; int bad = 0;
    if (d.pairs(0, 47, 14, 150) != 5) bad++;    // 뿌리의 두 가지: (5,9) (6,8) (7,7) (8,6) (9,5)
    if (d.pairs(3, 20, 14, 150) != 5) bad++;
    if (d.pairs(10, 30, 14, 150) != 5) bad++;
    if (d.pairs(15, 16, 14, 150) != 5) bad++;   // 붙어 있지만 다른 마디 아래
    $display("far pair, middle sum %s", bad ? "FAIL" : "PASS");
    bad = 0;
    if (d.pairs(0, 47, 12, 120) != 3) bad++;    // (5,7) (6,6) (7,5)
    if (d.pairs(0, 47, 17, 100) != 2) bad++;    // (8,9) (9,8)
    if (d.pairs(7, 40, 13, 150) != 4) bad++;
    $display("far pair, other sums %s", bad ? "FAIL" : "PASS");
    bad = 0;
    if (d.pairs(0, 1, 14, 150) != 5) bad++;     // 한 마디 아래의 이웃은 전에도 됐다
    if (d.pairs(46, 47, 14, 150) != 5) bad++;
    $display("neighbours still %s", bad ? "FAIL" : "PASS");
    bad = 0;
    if (d.triples(0, 20, 47, 21, 800) != 19) bad++;   // 합이 21인 5~9 셋: 19가지
    if (d.triples(2, 3, 33, 17, 300) != 6) bad++;     // (5,5,7)의 순열 3 + (5,6,6)의 순열 3
    if (d.triples(8, 24, 40, 27, 20) != 1) bad++;
    $display("three open %s", bad ? "FAIL" : "PASS");
  end
endmodule
