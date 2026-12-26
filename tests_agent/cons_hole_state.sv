// 빈 곳이 있는 값 집합의 큰 합에서 호출 사이에 상태가 바뀌는 경우: 값 집합의 조각을 정하는 상태 변수, 빈 곳이 생겼다 없어지는 집합,
// constraint_mode로 끄고 켜는 집합, rand_mode(0)로 굳힌 원소, 바뀌는 배열 크기(32개 앞뒤), 번갈아 푸는 두 객체, 같은 시드의 재현성.
class R;
  rand int a[]; int t; int p0, p1, p2, p3;
  constraint r { foreach (a[i]) a[i] inside {p0, [p1:p2], p3}; }
  constraint w { foreach (a[i]) a[i] inside {[-5000:5000]}; }
  constraint c { a.sum() == t; }
  function int check();
    int s = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (r.constraint_mode() && !(a[i] inside {p0, [p1:p2], p3})) bad++; if (a[i] < -5000 || a[i] > 5000) bad++; end
    return bad + (s != t);
  endfunction
endclass
module top;
  initial begin
    R x, y; int bad, keep[100];
    x = new; x.a = new[100]; bad = 0;
    x.p0 = 0; x.p1 = 500; x.p2 = 510; x.p3 = 2000;
    x.t = 60000; if (!x.randomize() || x.check()) bad++;
    x.p0 = -2000; x.p1 = -10; x.p2 = 10; x.p3 = 2000;                 // 집합이 통째로 옮겨 간다
    x.t = 0; if (!x.randomize() || x.check()) bad++;
    x.t = -6007; if (!x.randomize() || x.check()) bad++;
    x.p0 = 100; x.p1 = 101; x.p2 = 199; x.p3 = 200;                   // 빈 곳이 없어진다
    x.t = 15000; if (!x.randomize() || x.check()) bad++;
    x.p0 = 100; x.p1 = 150; x.p2 = 150; x.p3 = 200;                   // 세 값만 남는다
    x.t = 15050; if (!x.randomize() || x.check()) bad++;
    x.t = 15049; if (x.randomize()) bad++;                            // 50의 배수가 아니다
    x.p3 = 201; if (!x.randomize() || x.check()) bad++;               // 201이 생기면 풀린다
    $display("moving pieces %s", bad ? "FAIL" : "PASS");

    bad = 0; x.p0 = 0; x.p1 = 1000; x.p2 = 1000; x.p3 = 3000; x.t = 50500;
    if (x.randomize()) bad++;
    x.r.constraint_mode(0); if (!x.randomize() || x.check()) bad++;   // 집합을 끄면 풀린다
    x.r.constraint_mode(1); if (x.randomize()) bad++;
    x.t = 51000; if (!x.randomize() || x.check()) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");

    bad = 0; x.t = 51000; void'(x.randomize());
    foreach (keep[i]) keep[i] = x.a[i];
    for (int i = 0; i < 100; i += 2) x.a[i].rand_mode(0);             // 짝수 자리는 굳힌다
    begin int fixed; fixed = 0; for (int i = 0; i < 100; i += 2) fixed += x.a[i];
      x.t = fixed + 50 * 1000; if (!x.randomize() || x.check()) bad++;
      for (int i = 0; i < 100; i += 2) if (x.a[i] != keep[i]) bad++;
      x.t = fixed + 25 * 3000 + 5 * 1000; if (!x.randomize() || x.check()) bad++;
      for (int i = 0; i < 100; i += 2) if (x.a[i] != keep[i]) bad++;
      x.t = fixed + 500; if (x.randomize()) bad++; end
    x.rand_mode(1);
    $display("rand_mode %s", bad ? "FAIL" : "PASS");

    bad = 0;
    for (int n = 30; n <= 34; n++) begin
      x.a = new[n]; x.t = (n / 2) * 1000 + 3000; if (!x.randomize() || x.check() || x.a.size() != n) bad++;
      x.t = n * 3000; if (!x.randomize() || x.check()) bad++;
      x.t = n * 3000 - 500; if (x.randomize()) bad++;
    end
    $display("array size %s", bad ? "FAIL" : "PASS");

    bad = 0; y = new; y.a = new[64]; x.a = new[64];
    y.p0 = 1; y.p1 = 40; y.p2 = 60; y.p3 = 200;
    for (int i = 0; i < 4; i++) begin
      x.t = 64000 + i * 1000; if (!x.randomize() || x.check()) bad++;
      y.t = 3000 + i * 111; if (!y.randomize() || y.check()) bad++;
    end
    $display("two objects %s", bad ? "FAIL" : "PASS");

    bad = 0; y.t = 3333;
    y.srandom(77); void'(y.randomize()); foreach (y.a[i]) keep[i] = y.a[i];
    y.t = 4000; void'(y.randomize());
    y.t = 3333; y.srandom(77); void'(y.randomize());
    foreach (y.a[i]) if (keep[i] != y.a[i]) bad++;
    $display("same seed %s", bad || y.check() ? "FAIL" : "PASS");
  end
endmodule
