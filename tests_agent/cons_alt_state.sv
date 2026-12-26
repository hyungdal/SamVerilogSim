// 두 갈래가 모두 원소의 식인 합에서 호출 사이에 상태가 바뀌는 경우(세션 50): 갈래를 가르는 상태 변수(원소가 갈래를 옮긴다), 갈래마다의 곱하는 수(같아지면 한 트리,
// 달라지면 두 트리), 목표, rand_mode로 끈 원소, constraint_mode, 동적 배열의 크기. 지난 호출의 기록이 남아 있어도 답은 그 호출의 상태에 맞아야 한다.
class St;
  rand int b[]; int t, k, c1, c2, d;
  constraint r { foreach (b[i]) b[i] inside {[-9:20]}; }
  constraint c { b.sum() with (item.index < k ? c1 * item + d : c2 * item) == t; }
  constraint e { foreach (b[i]) if (i % 10 == 0) b[i] == 7; }
  function new(); b = new[100]; c1 = 1; c2 = -1; e.constraint_mode(0); endfunction
  function int val(); int s = 0; foreach (b[i]) begin s += i < k ? c1 * b[i] + d : c2 * b[i]; if (b[i] < -9 || b[i] > 20) return 1 << 30; end return s; endfunction
  function int alt(); foreach (b[i]) if (i % 10 == 0 && b[i] != 7) return 1; return 0; endfunction
endclass
module top;
  St s = new; int bad, keep[100];
  task automatic go(input int t, input int k, input int c1, input int c2, input int d);
    s.t = t; s.k = k; s.c1 = c1; s.c2 = c2; s.d = d; if (!s.randomize() || s.val() != t) bad++;
  endtask
  initial begin
    bad = 0; go(100, 50, 1, -1, 0); go(100, 10, 1, -1, 0); go(100, 90, 1, -1, 0); go(100, 0, 1, -1, 0); go(100, 100, 1, -1, 0); go(-100, 37, 1, -1, 0); go(100, 50, 1, -1, 0);
    $display("the split point moves %s", bad ? "FAIL" : "PASS");
    bad = 0; go(300, 50, 2, -1, 0); go(300, 50, 2, 2, 0); go(300, 50, -1, -1, 0); go(300, 50, 3, 1, 0); go(300, 50, 0, 1, 0); go(301, 50, 1, 1, 1); go(302, 50, 1, -1, 3);
    $display("multipliers change %s", bad ? "FAIL" : "PASS");
    bad = 0; go(1, 50, 1, -1, 0); go(-1, 50, 1, -1, 0); go(50 * 20 + 50 * 9, 50, 1, -1, 0); foreach (s.b[i]) if (s.b[i] != (i < 50 ? 20 : -9)) bad++; go(0, 50, 1, -1, 0);
    $display("target changes %s", bad ? "FAIL" : "PASS");
    bad = 0; foreach (s.b[i]) s.b[i] = i % 30 - 9; foreach (keep[i]) keep[i] = s.b[i];
    for (int i = 0; i < 100; i += 3) s.b[i].rand_mode(0);
    go(200, 50, 1, -1, 0); go(-200, 20, 2, -1, 1); for (int i = 0; i < 100; i += 3) if (s.b[i] != keep[i]) bad++;
    for (int i = 0; i < 100; i += 3) s.b[i].rand_mode(1);
    go(1400, 50, 1, -1, 0);   // 끈 원소가 다시 풀려야 닿는 목표
    $display("rand_mode of elements %s", bad ? "FAIL" : "PASS");
    bad = 0; s.e.constraint_mode(1); go(60, 50, 1, -1, 0); if (s.alt() != 0) bad++; go(-60, 50, 1, -1, 0); if (s.alt() != 0) bad++;
    s.c.constraint_mode(0); s.t = 5000; if (!s.randomize() || s.alt() != 0) bad++; s.c.constraint_mode(1); if (s.randomize()) bad++;
    go(50 * 20 + 50 * 9 - 5 * 13 - 5 * 16, 50, 1, -1, 0); s.e.constraint_mode(0); go(1449, 50, 1, -1, 0);
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");
    bad = 0; s.b = new[40]; go(100, 20, 1, -1, 0); s.b = new[3]; go(-25, 2, 1, -1, 4); s.b = new[0]; go(0, 5, 1, -1, 0); s.b = new[250]; go(-77, 100, 1, -1, 0); go(77, 249, -1, 2, 0);
    $display("array size changes %s", bad ? "FAIL" : "PASS");
  end
endmodule
