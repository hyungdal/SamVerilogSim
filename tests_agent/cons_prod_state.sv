// product()의 마디를 셈으로 굳히기에서 호출 사이에 상태가 바뀌는 경우(세션 47): 목표 값, 원소의 범위(상태 변수), rand_mode로 끈 원소(상태가 된다), constraint_mode,
// 동적 배열의 크기, 풀 수 없다가 다시 풀 수 있게 되는 목표. 지난 호출의 기록(Memo)을 다시 쓰는 길에서도 답이 맞아야 한다.
class C;
  rand int a[]; int t, hi;
  constraint r { foreach (a[i]) a[i] inside {[1:hi]}; }
  constraint c { a.product() == t; }
  function int ok(); int p = 1; foreach (a[i]) begin p *= a[i]; if (a[i] < 1 || a[i] > hi) return 0; end return p == t; endfunction   // 32비트에서 잘린 곱(2^30은 2^30 * 3^8로도 된다)
endclass
module top;
  C c = new; int bad, n3;
  initial begin
    c.a = new[12]; c.hi = 4;
    bad = 0; c.t = 1 << 12; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.t = 1 << 22; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.t = 81 * 16; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.t = 1; if (!c.randomize() || !c.ok()) bad++;
    $display("target changes %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 3 * 5 * 7 * 16; if (c.randomize()) bad++;          // 4까지로는 5와 7을 만들 수 없다
    c.hi = 7; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.hi = 2; if (c.randomize()) bad++; c.t = 1 << 9; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    $display("element range changes %s", bad ? "FAIL" : "PASS");
    bad = 0; c.hi = 4; c.t = 9 * 64; c.a = new[30];
    foreach (c.a[i]) c.a[i] = 1;
    c.a[4] = 3; c.a[5] = 3; c.a[4].rand_mode(0); c.a[5].rand_mode(0);   // 두 원소는 상태 3이다: 나머지의 곱은 64다
    repeat (3) begin
      if (!c.randomize() || !c.ok() || c.a[4] != 3 || c.a[5] != 3) bad++;
      n3 = 0; foreach (c.a[i]) n3 += c.a[i] == 3; if (n3 != 2) bad++;
    end
    c.t = 3 * 64; if (c.randomize()) bad++;                             // 상태의 곱이 9라서 3 * 64는 만들 수 없다
    c.t = 9 * 64; c.a[5].rand_mode(1); repeat (2) if (!c.randomize() || !c.ok() || c.a[4] != 3) bad++;
    c.a[4].rand_mode(1);
    $display("rand_mode turns elements into state %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 7; if (c.randomize()) bad++;
    c.c.constraint_mode(0); repeat (2) if (!c.randomize()) bad++; foreach (c.a[i]) if (c.a[i] < 1 || c.a[i] > 4) bad++;
    c.c.constraint_mode(1); if (c.randomize()) bad++; c.t = 6; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 1 << 20;
    c.a = new[10]; repeat (2) if (!c.randomize() || !c.ok() || c.a.size() != 10) bad++;   // 4가 열 개여야 한다
    foreach (c.a[i]) if (c.a[i] != 4) bad++;
    c.a = new[9]; if (c.randomize()) bad++;
    c.a = new[48]; repeat (2) if (!c.randomize() || !c.ok()) bad++;
    c.a = new[1]; if (c.randomize()) bad++; c.t = 3; if (!c.randomize() || c.a[0] != 3) bad++;
    $display("array size changes %s", bad ? "FAIL" : "PASS");
  end
endmodule
