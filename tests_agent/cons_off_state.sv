// 0에서 시작하지 않는 큰 합에서 호출 사이에 상태가 바뀌는 경우: 범위의 시작이 0, 양수, 음수, 0을 걸친 범위로 옮겨 가고(같은 제약, 다른 회로 폭),
// 배열 크기가 바뀌고, rand_mode로 끈 원소가 상태가 되고, constraint_mode로 범위를 껐다 켜고, 같은 클래스의 두 객체를 번갈아 푼다. 같은 시드는 같은 답을 낸다.
class S;
  rand int a[]; int lo, hi, t;
  constraint r { foreach (a[i]) a[i] inside {[lo:hi]}; }
  constraint c { a.sum() == t; }
  function int check();
    int s = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (a[i] < lo || a[i] > hi) bad++; end
    return bad + (s != t);
  endfunction
  function void set(int l, int h, int k); lo = l; hi = h; t = (a.size() * (l + h)) / 2 + k; endfunction
endclass
module top;
  initial begin
    S s, u; int bad, keep[];
    s = new; s.a = new[200]; bad = 0;
    s.set(0, 500, 7); if (!s.randomize() || s.check()) bad++;
    s.set(1, 500, -900); if (!s.randomize() || s.check()) bad++;
    s.set(300, 1000, 11111); if (!s.randomize() || s.check()) bad++;
    s.set(-1000, -300, -11111); if (!s.randomize() || s.check()) bad++;
    s.set(-700, 300, 5); if (!s.randomize() || s.check()) bad++;
    s.set(0, 500, -3); if (!s.randomize() || s.check()) bad++;
    s.set(-1, 0, 30); if (!s.randomize() || s.check()) bad++;
    s.set(100000, 100003, 1); if (!s.randomize() || s.check()) bad++;
    $display("moving range %s", bad ? "FAIL" : "PASS");

    bad = 0;   // 크기가 바뀐다(32개보다 적으면 이 길을 쓰지 않는다)
    foreach (s.a[i]) ;
    for (int n = 20; n <= 420; n += 57) begin s.a = new[n]; s.set(-20, 90, n % 9); if (!s.randomize() || s.check()) bad++; end
    $display("changing size %s", bad ? "FAIL" : "PASS");

    bad = 0; s.a = new[150]; s.set(10, 60, 0); if (!s.randomize() || s.check()) bad++;
    keep = s.a;
    for (int i = 0; i < 150; i += 3) s.a[i].rand_mode(0);   // 셋에 하나는 지금 값으로 굳는다
    s.t += 500; if (!s.randomize() || s.check()) bad++;
    for (int i = 0; i < 150; i += 3) if (s.a[i] != keep[i]) bad++;
    s.t = 0; foreach (s.a[i]) s.t += (i % 3 == 0) ? keep[i] : 60; if (!s.randomize() || s.check()) bad++;   // 나머지는 모두 60
    s.t++; if (s.randomize()) bad++;
    for (int i = 0; i < 150; i += 3) s.a[i].rand_mode(1);
    if (!s.randomize() || s.check()) bad++;
    $display("rand_mode %s", bad ? "FAIL" : "PASS");

    bad = 0; s.set(10, 60, 0); s.t = 150 * 61;   // 범위 밖의 합
    if (s.randomize()) bad++;
    s.r.constraint_mode(0); if (!s.randomize()) bad++;
    begin int x = 0; foreach (s.a[i]) x += s.a[i]; if (x != s.t) bad++; end
    s.r.constraint_mode(1); if (s.randomize()) bad++;
    s.t = 150 * 60; if (!s.randomize() || s.check()) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");

    bad = 0; u = new; u.a = new[150]; s.a = new[150];
    for (int i = 0; i < 6; i++) begin
      s.set(5 + i, 80, i); u.set(-80, -5 - i, -i);
      if (!s.randomize() || s.check()) bad++;
      if (!u.randomize() || u.check()) bad++;
    end
    $display("two objects %s", bad ? "FAIL" : "PASS");

    bad = 0; s.set(-50, 250, 123);
    s.srandom(77); void'(s.randomize()); keep = s.a;
    s.srandom(78); void'(s.randomize()); if (s.a == keep) bad++;
    s.srandom(77); void'(s.randomize()); if (s.a != keep) bad++;
    $display("same seed %s", bad || s.check() ? "FAIL" : "PASS");
  end
endmodule
