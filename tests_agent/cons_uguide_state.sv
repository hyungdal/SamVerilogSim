// 셈으로 뽑는 unique와 합, 호출 사이에 상태가 바뀌는 경우: 빠듯한 합과 느슨한 합을 오가는 목표(지난 호출을 기억해 처음부터 정렬된 쪽으로 편다),
// constraint_mode로 합을 껐다 켬, rand_mode(0)로 상태가 된 원소(그 unique는 정렬된 쪽을 쓰지 않으므로 느슨한 합으로 본다)와 다시 켠 뒤의 빠듯한 합, 번갈아 푸는 두 객체,
// 바뀌는 배열 크기, 같은 시드로 다시 풀면 같은 답이 나오는지.
class U #(int N = 4, int W = 4);
  rand bit [W-1:0] a[N]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
endclass
class Q;
  rand bit [7:0] d[]; int k;
  constraint u { unique {d}; }
  constraint s { d.sum() with (int'(item)) == k; }
  function bit ok();
    int t; t = 0;
    foreach (d[i]) begin t += d[i]; foreach (d[j]) if (i < j && d[i] == d[j]) return 0; end
    return t == k;
  endfunction
endclass
module top;
  int tight[5] = '{1770 + 30, 7000, 1770 + 200, 60 * 255 - 1770 - 30, 1770 + 1};
  initial begin
    U #(60, 8) b; U #(50, 7) c; Q q; int bad; bit [7:0] keep[60];
    b = new; bad = 0;
    foreach (tight[i]) begin b.k = tight[i]; if (!b.randomize() || !b.ok()) bad++; end
    $display("moving target %s", bad ? "FAIL" : "PASS"); bad = 0;
    b.k = 1770 + 40; b.s.constraint_mode(0);
    if (!b.randomize()) bad++; foreach (b.a[i]) foreach (b.a[j]) if (i < j && b.a[i] == b.a[j]) bad++;
    b.s.constraint_mode(1); if (!b.randomize() || !b.ok()) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS"); bad = 0;
    b.a[7] = 250; b.a[7].rand_mode(0); b.k = 7000;
    if (!b.randomize() || !b.ok() || b.a[7] != 250) bad++;
    b.a[7].rand_mode(1); b.k = 1770 + 40;
    if (!b.randomize() || !b.ok() || b.a[7] > 99) bad++;
    $display("rand_mode %s", bad ? "FAIL" : "PASS"); bad = 0;
    c = new;
    repeat (2) begin
      b.k = 1770 + 25; c.k = 1225 + 35;
      if (!b.randomize() || !b.ok()) bad++;
      if (!c.randomize() || !c.ok()) bad++;
    end
    $display("two objects %s", bad ? "FAIL" : "PASS"); bad = 0;
    q = new;
    q.d = new[50]; q.k = 1225 + 60; if (!q.randomize() || !q.ok() || q.d.size() != 50) bad++;
    q.d = new[70]; q.k = 2415 + 60; if (!q.randomize() || !q.ok() || q.d.size() != 70) bad++;
    q.d = new[5]; q.k = 300; if (!q.randomize() || !q.ok() || q.d.size() != 5) bad++;
    q.d = new[50]; q.k = 50 * 255 - 1225 - 60; if (!q.randomize() || !q.ok()) bad++;
    $display("array size %s", bad ? "FAIL" : "PASS"); bad = 0;
    b.k = 1770 + 80;
    b.srandom(11); if (!b.randomize() || !b.ok()) bad++; keep = b.a;
    b.srandom(12); if (!b.randomize() || !b.ok() || b.a == keep) bad++;
    b.srandom(11); if (!b.randomize() || !b.ok() || b.a != keep) bad++;
    $display("same seed, same answer %s", bad ? "FAIL" : "PASS");
  end
endmodule
