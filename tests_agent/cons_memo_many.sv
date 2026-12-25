// 펼친 논리식 다시 쓰기: 기록을 두는 자리(16개)보다 많은 제약 블록을 돌려 가며 푼다.
// 버려진 기록의 블록으로 돌아와도, 남아 있는 기록의 블록으로 돌아와도 제약을 지켜야 한다. 같은 블록의 std::randomize()와 섞인 경우도 본다.
class C #(int K = 1);
  rand bit [15:0] a[60];
  int unsigned top;
  constraint c { foreach (a[i]) { a[i] <= top; if (i > 0) a[i] >= a[i-1] + K; } }
  function new(); top = 100 * K; endfunction
  function void setTop(int unsigned t); top = t; endfunction
  function bit ends(bit [15:0] lo, bit [15:0] hi); return a[0] == lo && a[59] == hi; endfunction
  function bit ok();
    foreach (a[i]) if (a[i] > top || (i > 0 && a[i] < a[i-1] + K)) return 0;
    return 1;
  endfunction
  function int run(int n);   // n번 풀어 틀린 횟수
    int bad = 0;
    repeat (n) if (!randomize() || !ok()) bad++;
    return bad;
  endfunction
endclass

`define ALL(X) \
  X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15) X(16) X(17) X(18) X(19)
`define DECL(k) C #(k) c``k = new;
`define RUN3(k) bad += c``k.run(3);
`define RUN1(k) bad += c``k.run(1);
`define TIGHT(k) c``k.setTop(59 * k); bad += c``k.run(2); if (!c``k.ends(0, 59 * k)) bad++;
`define OVER(k) c``k.setTop(59 * k - 1); if (c``k.randomize()) bad++; c``k.setTop(100 * k);

module top;
  `ALL(`DECL)
  initial begin
    int bad; bit [15:0] v[60]; int unsigned lim;
    bad = 0; `ALL(`RUN3)
    $display("19 blocks, 3 calls each %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0; repeat (2) begin `ALL(`RUN1) end                       // 돌 때마다 기록이 버려져 있다
    $display("round robin %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0; `ALL(`TIGHT)                                           // 해가 하나뿐인 상태로 바꾼다
    $display("state changed in every block %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0; `ALL(`OVER) `ALL(`RUN1)
    $display("unsolvable, then solvable %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    for (int r = 0; r < 4; r++) begin
      lim = 1000 + 500 * r;
      if (!std::randomize(v) with { foreach (v[i]) { v[i] <= lim; if (i > 0) v[i] > v[i-1]; } }) bad++;
      foreach (v[i]) if (v[i] > lim || (i > 0 && v[i] <= v[i-1])) bad++;
      bad += c1.run(1) + c19.run(1);
    end
    lim = 58; if (std::randomize(v) with { foreach (v[i]) { v[i] <= lim; if (i > 0) v[i] > v[i-1]; } }) bad++;
    $display("std::randomize in between %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
