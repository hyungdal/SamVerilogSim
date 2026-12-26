// 빈 곳이 있는 값 집합의 큰 합의 실패와 거부: 격자에 없는 합(0 아니면 1000인 원소의 합 1500), 합의 집합의 빈 곳에 든 합,
// 가장 작은 합보다 작거나 가장 큰 합보다 큰 합, `randomize() with`로 더한 모순, 값 집합이 비는 경우. 실패하면 값은 그대로 남고, 풀 수 있게 바꾸면 다시 풀린다.
// 고치기 전 빌드는 격자에 없는 합을 풀 수 없다고 알아내는 데 시간이 오래 걸린다.
class T;
  rand int a[200]; int t;
  constraint r { foreach (a[i]) a[i] inside {0, 1000}; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] != 0 && a[i] != 1000) bad++; end return bad + (s != t); endfunction
endclass
class K;   // 40개: 합은 1000의 배수에서 0~400만큼 위에만 있다
  rand int a[40]; int t; int lim;
  constraint r { foreach (a[i]) a[i] inside {[0:10], [1000:1010]}; }
  constraint m { foreach (a[i]) a[i] <= lim; }
  constraint c { a.sum() == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (!(a[i] inside {[0:10], [1000:1010]})) bad++; end return bad + (s != t); endfunction
endclass
module top;
  initial begin
    T t; K k; int bad, keep[200];
    t = new; bad = 0;
    t.t = 100000; if (!t.randomize() || t.check()) bad++;
    foreach (keep[i]) keep[i] = t.a[i];
    t.t = 100500; if (t.randomize()) bad++;      // 격자에 없다
    t.t = 1; if (t.randomize()) bad++;
    t.t = 199999; if (t.randomize()) bad++;
    t.t = -1000; if (t.randomize()) bad++;       // 가장 작은 합보다 작다
    t.t = 201000; if (t.randomize()) bad++;      // 가장 큰 합보다 크다
    foreach (keep[i]) if (keep[i] != t.a[i]) bad++;
    $display("off the lattice %s", bad ? "FAIL" : "PASS");
    bad = 0;
    t.t = 101000; if (!t.randomize() || t.check()) bad++;
    t.t = 200000; if (!t.randomize() || t.check()) bad++;
    $display("solvable again %s", bad ? "FAIL" : "PASS");

    k = new; k.lim = 2000; bad = 0;
    k.t = 20200; if (!k.randomize() || k.check()) bad++;
    foreach (keep[i]) if (i < 40) keep[i] = k.a[i];
    k.t = 20401; if (k.randomize()) bad++;       // 20000 + 400 바로 위: 빈 곳
    k.t = 20999; if (k.randomize()) bad++;       // 21000 바로 아래
    k.t = 500; if (k.randomize()) bad++;
    k.t = 40401; if (k.randomize()) bad++;
    foreach (k.a[i]) if (keep[i] != k.a[i]) bad++;
    k.t = 20400; if (!k.randomize() || k.check()) bad++;
    k.t = 21000; if (!k.randomize() || k.check()) bad++;
    $display("in a hole of the sums %s", bad ? "FAIL" : "PASS");

    bad = 0; k.t = 20200;
    if (k.randomize() with { foreach (a[i]) a[i] != 1000 + (i % 11); }) begin end   // 풀리든 아니든 맞기만 하면 된다
    if (k.check()) bad++;
    if (k.randomize() with { foreach (a[i]) a[i] > 10; }) bad++;                    // 모두 큰 쪽이면 합이 40000 이상이다
    if (k.randomize() with { foreach (a[i]) a[i] inside {[11:999]}; }) bad++;       // 값 집합이 빈다
    k.lim = 500; if (k.randomize()) bad++;                                          // 큰 쪽이 막히면 합은 400까지다
    k.t = 123; if (!k.randomize() || k.check()) bad++;
    k.lim = 1000; k.t = 17000; if (!k.randomize() || k.check()) bad++;              // 큰 쪽은 1000만 남는다
    k.t = 17001; if (!k.randomize() || k.check()) bad++;
    k.t = 40001; if (k.randomize()) bad++;
    $display("with contradictions %s", bad ? "FAIL" : "PASS");
  end
endmodule
