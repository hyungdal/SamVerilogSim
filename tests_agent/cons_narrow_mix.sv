// 다른 기능과의 조합. 좁힌 합이 unique, 한 배열의 두 합, 값이 열린 합(`< k`, `== 난수 변수`), soft, dist, `randomize() with`, 큐, 64비트 원소, `+`로 길게 이은 식과 함께 맞는지 본다.
class U;   // unique와 합: 서로 다른 값 34개(합이 빠듯하지 않은 목표만 본다)
  rand int a[34]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-500:500]}; unique {a}; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -500 || a[i] > 500) bad++; foreach (a[j]) if (j > i && a[i] == a[j]) bad++; end return bad + (s != t); endfunction
endclass
class P;   // 한 배열의 두 합, 0을 걸친 범위
  rand int a[128]; int h, t;
  constraint r { foreach (a[i]) a[i] inside {[-50:50]}; }
  constraint c1 { a.sum() with (item.index < 64 ? item : 0) == h; }
  constraint c2 { a.sum() == t; }
  function int check(); int s = 0, f = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (i < 64) f += a[i]; if (a[i] < -50 || a[i] > 50) bad++; end return bad + (s != t) + (f != h); endfunction
endclass
class O;   // 값이 열린 합
  rand int a[64]; rand int tot; rand bit signed [15:0] v; int k;
  constraint r { foreach (a[i]) a[i] inside {[-9:9]}; }
  constraint c1 { a.sum() < k; a.sum() >= k - 20; }
  constraint c2 { tot == a.sum(); v inside {[-400:400]}; }
  function int sum(); int s = 0; foreach (a[i]) s += a[i]; return s; endfunction
endclass
class Q;   // 큐, soft, dist
  rand int q[$]; rand longint l[40]; int t; longint tl;
  constraint r { foreach (q[i]) { q[i] inside {[-100:100]}; soft q[i] >= 0; } q[0] dist {-100 := 1, 100 := 1}; }
  constraint c { q.sum() == t; l.sum() == tl; foreach (l[i]) l[i] inside {[-5:5]}; }
  function int check(); int s = 0, bad = 0; longint u = 0; foreach (q[i]) begin s += q[i]; if (q[i] < -100 || q[i] > 100) bad++; end foreach (l[i]) begin u += l[i]; if (l[i] < -5 || l[i] > 5) bad++; end return bad + (s != t) + (u != tl) + !(q[0] inside {-100, 100}); endfunction
endclass
class L;   // `+`로 길게 이은 식
  rand int a[36]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-20:20]}; }
  constraint c { a[0]+a[1]+a[2]+a[3]+a[4]+a[5]+a[6]+a[7]+a[8]+a[9]+a[10]+a[11]+a[12]+a[13]+a[14]+a[15]+a[16]+a[17]+a[18]+a[19]+a[20]+a[21]+a[22]+a[23]+a[24]+a[25]+a[26]+a[27]+a[28]+a[29]+a[30]+a[31]+a[32]+a[33]+a[34]+a[35] == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] < -20 || a[i] > 20) bad++; end return bad + (s != t); endfunction
endclass
module top;
  U u; P p; O o; Q q; L l;
  initial begin
    int bad;
    u = new; bad = 0;
    u.t = 0; if (!u.randomize() || u.check()) bad++;
    u.t = 2150; if (!u.randomize() || u.check()) bad++;
    u.t = -1800; if (!u.randomize() || u.check()) bad++;
    $display("unique and sum %s", bad ? "FAIL" : "PASS");

    p = new; bad = 0;
    for (int i = 0; i < 5; i++) begin p.h = (i - 2) * 900; p.t = (2 - i) * 700 + i; if (!p.randomize() || p.check()) bad++; end
    p.h = -3200; p.t = 0; if (!p.randomize() || p.check()) bad++;
    p.h = -3200; p.t = 1; if (p.randomize()) bad++;
    $display("two sums over one array %s", bad ? "FAIL" : "PASS");

    o = new; bad = 0;
    for (int i = 0; i < 6; i++) begin
      o.k = (i - 3) * 150;
      if (!o.randomize() || o.sum() >= o.k || o.sum() < o.k - 20 || o.tot != o.sum()) bad++;
      foreach (o.a[j]) if (o.a[j] < -9 || o.a[j] > 9) bad++;
    end
    o.c1.constraint_mode(0);
    for (int i = 0; i < 4; i++) begin if (!o.randomize() with { tot == v; v < -100 * i; } || o.tot != o.sum() || o.tot != o.v || o.v >= -100 * i) bad++; end
    $display("open sums %s", bad ? "FAIL" : "PASS");

    q = new; bad = 0;
    for (int i = 0; i < 5; i++) begin
      q.q = {}; for (int j = 0; j < 50 + i; j++) q.q.push_back(0);
      q.t = (i - 2) * 1500; q.tl = (2 - i) * 90; if (!q.randomize() || q.check()) bad++;
    end
    q.t = 3000; q.tl = 0; if (!q.randomize() with { q[1] == -100; q[2] < -90; } || q.check() || q.q[1] != -100 || q.q[2] >= -90) bad++;
    $display("queue, soft, dist, with, longint %s", bad ? "FAIL" : "PASS");

    l = new; bad = 0;
    for (int t = -720; t <= 720; t += 180) begin l.t = t; if (!l.randomize() || l.check()) bad++; end
    l.t = 721; if (l.randomize()) bad++;
    $display("long plus chain %s", bad ? "FAIL" : "PASS");
  end
endmodule
