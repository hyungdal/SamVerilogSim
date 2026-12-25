// 펼친 논리식 다시 쓰기: 호출 사이에 상태가 바뀌면 지난 기록을 쓰면 안 된다.
// 기록의 앞에서 달라지는 경우(범위), 끝에서 달라지는 경우(마지막 제약의 상수), 가운데(묶는 자리), 두 상태를 번갈아 쓰는 경우,
// 풀 수 없는 상태를 지나 다시 풀 수 있게 되는 경우를 본다. 지난 상태의 절이 남아 있으면 검사가 틀린다.
class St;
  rand bit [15:0] a[120];
  int unsigned lo, hi; bit [15:0] pin; int pinAt;
  constraint c { foreach (a[i]) { a[i] >= lo; a[i] <= hi; if (i > 0) a[i] >= a[i-1]; } a[pinAt] == pin; }
  function bit ok();
    foreach (a[i]) if (a[i] < lo || a[i] > hi || (i > 0 && a[i] < a[i-1])) return 0;
    return a[pinAt] == pin;
  endfunction
  function void set(int unsigned l, int unsigned h, int at, bit [15:0] p); lo = l; hi = h; pinAt = at; pin = p; endfunction
endclass

// 상태가 식의 모양을 바꾼다: 조건이 상태라 한쪽 가지만 펴진다
class Sel;
  rand bit [11:0] a[100];
  bit up; int step;
  constraint c { foreach (a[i]) if (i > 0) { if (up) a[i] >= a[i-1] + step; else a[i] + step <= a[i-1]; } a[0] < 12'd3000; a[99] < 12'd3000; }
  function bit ok();
    foreach (a[i]) if (i > 0) begin
      if (up && a[i] < a[i-1] + step) return 0;
      if (!up && a[i] + step > a[i-1]) return 0;
    end
    return a[0] < 3000 && a[99] < 3000;
  endfunction
endclass

module top;
  initial begin
    St s; Sel e; int bad; bit [15:0] keep[120];
    s = new; bad = 0;
    s.set(0, 1000, 60, 500); repeat (4) if (!s.randomize() || !s.ok()) bad++;
    $display("same state %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    s.set(500, 600, 60, 550); repeat (3) if (!s.randomize() || !s.ok()) bad++;   // 첫 절부터 다르다
    s.set(0, 1000, 60, 500); repeat (3) if (!s.randomize() || !s.ok()) bad++;
    $display("range changed %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    for (int k = 0; k < 6; k++) begin s.set(0, 1000, 60, 16'(100 + 150 * k)); if (!s.randomize() || !s.ok()) bad++; end   // 마지막 제약만 다르다
    for (int k = 0; k < 6; k++) begin s.set(0, 1000, 20 * k, 500); if (!s.randomize() || !s.ok()) bad++; end              // 묶는 자리가 다르다
    $display("pin changed %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    repeat (4) begin
      s.set(0, 300, 0, 0); if (!s.randomize() || !s.ok()) bad++;
      s.set(40000, 40100, 119, 40100); if (!s.randomize() || !s.ok()) bad++;
    end
    $display("alternating %s", bad == 0 ? "PASS" : "FAIL");
    bad = 0;
    s.set(0, 1000, 60, 500); repeat (3) if (!s.randomize() || !s.ok()) bad++;
    keep = s.a;
    s.set(0, 1000, 60, 1001); if (s.randomize()) bad++; if (s.a != keep) bad++;   // pin이 범위 밖이다
    s.set(700, 600, 60, 650); if (s.randomize()) bad++; if (s.a != keep) bad++;   // lo > hi
    s.set(0, 1000, 60, 500); repeat (2) if (!s.randomize() || !s.ok()) bad++;
    s.set(0, 1000, 60, 1001); if (s.randomize()) bad++;
    s.set(0, 1000, 60, 1000); if (!s.randomize() || !s.ok() || s.a[119] != 1000) bad++;
    $display("unsolvable in between %s", bad == 0 ? "PASS" : "FAIL");
    e = new; bad = 0;
    e.up = 1; e.step = 5; repeat (3) if (!e.randomize() || !e.ok()) bad++;
    e.up = 0; repeat (3) if (!e.randomize() || !e.ok()) bad++;
    e.step = 30; repeat (2) if (!e.randomize() || !e.ok()) bad++;
    e.up = 1; repeat (2) if (!e.randomize() || !e.ok()) bad++;
    e.step = 31; if (e.randomize()) bad++;                                         // 99 * 31 > 2999
    e.step = 30; if (!e.randomize() || !e.ok()) bad++;
    $display("branch chosen by state %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
