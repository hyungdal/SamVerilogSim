// 셈으로 뽑는 unique와 합의 실패: 가장 작은 합보다 작거나 가장 큰 합보다 큰 목표, 원소의 범위 때문에 닿을 수 없는 목표,
// 고정한 원소 때문에 풀 수 없는 목표, 고정한 두 원소의 값이 같은 경우, x가 든 목표. 실패하면 값이 남아야 하고, 풀 수 있게 바꾸면 다시 풀려야 한다.
class U;
  rand bit [7:0] a[60]; int k; bit lim;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  constraint r { if (lim) foreach (a[i]) a[i] < 100; }
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
endclass
module top;
  initial begin
    U b; int bad; bit [7:0] keep[60];
    b = new; bad = 0;
    b.k = 1770 + 20; if (!b.randomize() || !b.ok()) bad++; keep = b.a;
    b.k = 1769; if (b.randomize() || b.a != keep) bad++;
    b.k = 60 * 255 - 1770 + 1; if (b.randomize() || b.a != keep) bad++;
    $display("below the smallest sum, above the largest %s", bad ? "FAIL" : "PASS"); bad = 0;
    b.lim = 1;
    b.k = 60 * 99 - 1770 + 1; if (b.randomize() || b.a != keep) bad++;
    b.k = 60 * 99 - 1770 - 15; if (!b.randomize() || !b.ok()) bad++; foreach (b.a[i]) if (b.a[i] >= 100) bad++;
    $display("out of reach because of the element range %s", bad ? "FAIL" : "PASS"); bad = 0;
    b.lim = 0; keep = b.a;
    b.k = 1770 + 20; if (b.randomize() with { a[0] == 200; } || b.a != keep) bad++;
    b.k = 1711 + 200; if (!b.randomize() with { a[0] == 200; } || !b.ok() || b.a[0] != 200) bad++;
    $display("out of reach because of a pinned element %s", bad ? "FAIL" : "PASS"); bad = 0;
    keep = b.a;
    b.k = 1770 + 300; if (b.randomize() with { a[3] == 9; a[4] == 9; } || b.a != keep) bad++;
    if (!b.randomize() with { a[3] == 9; a[4] == 10; } || !b.ok() || b.a[3] != 9 || b.a[4] != 10) bad++;
    $display("two elements pinned to one value %s", bad ? "FAIL" : "PASS"); bad = 0;
    keep = b.a;
    b.k = 'x; if (b.randomize() || b.a != keep) bad++;
    b.k = 1770 + 20; if (!b.randomize() || !b.ok()) bad++;
    $display("x in the target, then recovery %s", bad ? "FAIL" : "PASS");
  end
endmodule
