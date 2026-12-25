// unique와 합의 경계: 원소 수(정렬된 쪽을 쓰기 시작하는 넷과 그 아래의 셋), 가장 작은 합과 큰 합(해가 한 묶음뿐),
// 그보다 1 작거나 큰 합(해가 없고 값이 그대로 남는다), 값의 가짓수와 같은 원소 수(순열: 합이 하나뿐), 가짓수보다 많은 원소.
class U #(int N = 4, int W = 4);
  rand bit [W-1:0] a[N]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
  function int top(); int m; m = 0; foreach (a[i]) if (a[i] > m) m = a[i]; return m; endfunction
  function int bot(); int m; m = 1 << W; foreach (a[i]) if (a[i] < m) m = a[i]; return m; endfunction
endclass
module top;
  initial begin
    U #(3, 4) u3; U #(4, 4) u4; U #(9, 5) u9; U #(16, 4) p; U #(17, 4) over; U #(4, 2) p2; int bad; bit [3:0] keep[4];
    u3 = new; bad = 0;
    u3.k = 3; if (!u3.randomize() || !u3.ok() || u3.top() != 2) bad++;
    u3.k = 42; if (!u3.randomize() || !u3.ok() || u3.bot() != 13) bad++;
    u3.k = 2; if (u3.randomize()) bad++;
    u3.k = 43; if (u3.randomize()) bad++;
    u3.k = 20; repeat (4) if (!u3.randomize() || !u3.ok()) bad++;
    $display("three %s", bad ? "FAIL" : "PASS");

    u4 = new; bad = 0;
    u4.k = 6; if (!u4.randomize() || !u4.ok() || u4.top() != 3) bad++;        // {0, 1, 2, 3}뿐이다
    u4.k = 7; if (!u4.randomize() || !u4.ok() || u4.top() != 4) bad++;        // {0, 1, 2, 4}뿐이다
    u4.k = 54; if (!u4.randomize() || !u4.ok() || u4.bot() != 12) bad++;      // {12, 13, 14, 15}뿐이다
    u4.k = 53; if (!u4.randomize() || !u4.ok() || u4.bot() != 11) bad++;
    foreach (keep[i]) keep[i] = u4.a[i];
    u4.k = 5; if (u4.randomize()) bad++;
    u4.k = 55; if (u4.randomize()) bad++;
    u4.k = -1; if (u4.randomize()) bad++;
    foreach (keep[i]) if (keep[i] !== u4.a[i]) bad++;                         // 실패하면 값이 그대로다
    u4.k = 30; repeat (4) if (!u4.randomize() || !u4.ok()) bad++;
    $display("four %s", bad ? "FAIL" : "PASS");

    u9 = new; bad = 0;
    u9.k = 36; if (!u9.randomize() || !u9.ok() || u9.top() != 8) bad++;
    u9.k = 37; if (!u9.randomize() || !u9.ok() || u9.top() != 9) bad++;
    u9.k = 35; if (u9.randomize()) bad++;
    u9.k = 243; if (!u9.randomize() || !u9.ok() || u9.bot() != 23) bad++;
    u9.k = 244; if (u9.randomize()) bad++;
    for (int k = 36; k <= 243; k += 23) begin u9.k = k; if (!u9.randomize() || !u9.ok()) bad++; end
    $display("nine %s", bad ? "FAIL" : "PASS");

    p = new; bad = 0;                                                         // 16개가 4비트: 0~15의 순열, 합은 120뿐
    p.k = 120; repeat (3) if (!p.randomize() || !p.ok()) bad++;
    p.k = 119; if (p.randomize()) bad++;
    p.k = 121; if (p.randomize()) bad++;
    p2 = new; p2.k = 6; repeat (3) if (!p2.randomize() || !p2.ok()) bad++;
    p2.k = 7; if (p2.randomize()) bad++;
    $display("permutation %s", bad ? "FAIL" : "PASS");

    over = new; bad = 0;                                                      // 17개는 4비트에서 서로 다를 수 없다
    over.k = 136; if (over.randomize()) bad++;
    over.constraint_mode(0); over.s.constraint_mode(1);
    if (!over.randomize()) bad++; else begin int t; t = 0; foreach (over.a[i]) t += over.a[i]; if (t != 136) bad++; end
    $display("too many %s", bad ? "FAIL" : "PASS");
  end
endmodule
