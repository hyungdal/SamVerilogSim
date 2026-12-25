// 제약의 foreach와 배열 크기 (18.5.8.1): 원소마다 본문을 펴고, size() 제약이 있으면 크기를 먼저 정해 배열을 그 크기로 맞춘다.
class A;
  rand bit [7:0] arr[5];
  rand bit [3:0] d[];
  rand int q[$];
  rand bit [7:0] m[3][4];
  rand int nest[][];
  rand bit [3:0] bq[$:5];
  rand bit [3:0] av[int];
  rand bit [7:0] n;
  rand bit [5:0] vec;
  int assoc[string];
  constraint c1 { foreach (arr[k]) arr[k] inside {[10:20]}; foreach (arr[k]) if (k > 0) arr[k] > arr[k-1]; }
  constraint c2 { foreach (d[k]) d[k] == k + 1; d.size() inside {[3:6]}; }                      // foreach가 size보다 앞에 있어도 된다
  constraint c3 { q.size() == d.size() + 1; foreach (q[k]) q[k] inside {[-5:5]}; }             // 다른 배열의 크기에 달린 크기
  constraint c4 { foreach (m[a, b]) m[a][b] == a * 4 + b; }
  constraint c5 { nest.size() == 3; foreach (nest[a]) nest[a].size() == a + 1; foreach (nest[a, b]) nest[a][b] == a * 10 + b; }   // 안쪽 배열의 크기는 바깥이 정해진 뒤에
  constraint c6 { bq.size() >= 4; }                                                              // 큐의 한계(6개)를 넘지 않는다
  constraint c7 { foreach (av[k]) av[k] == 4'(k + 1); foreach (assoc[s]) assoc[s] > 0 -> n == 7; }
  constraint c8 { foreach (vec[k]) k < 3 -> vec[k] == k[0]; }                                   // 벡터의 비트
  function new; av[3] = 0; av[7] = 0; av[-2] = 0; assoc["a"] = 1; endfunction
endclass
class B;
  rand int d[];
  rand bit [7:0] n;
  int lim = 3;
  constraint c1 { d.size() == n; n inside {[2:4]}; }
  constraint c2 { foreach (d[i]) d[i] == i * n; }
endclass
class U; rand int a[]; int lim = 3; constraint c { a.size() == lim; foreach (a[i]) a[i] inside {[1:3]}; a.sum() == 100; } endclass
module t;
  A o = new; B b = new; U u = new; int fails = 0, k; int loc[]; bit [3:0] lq[$]; int seen[int];
  initial begin
    repeat (30) begin
      if (!o.randomize()) fails++;
      foreach (o.arr[i]) if (!(o.arr[i] inside {[10:20]})) fails++;
      for (int i = 1; i < 5; i++) if (!(o.arr[i] > o.arr[i-1])) fails++;
      if (!(o.d.size() inside {[3:6]})) fails++; seen[o.d.size()] = 1;
      foreach (o.d[i]) if (o.d[i] != i + 1) fails++;
      if (o.q.size() != o.d.size() + 1) fails++;
      foreach (o.q[i]) if (!(o.q[i] inside {[-5:5]})) fails++;
      foreach (o.m[x, y]) if (o.m[x][y] != x * 4 + y) fails++;
      if (o.nest.size() != 3) fails++;
      foreach (o.nest[x]) if (o.nest[x].size() != x + 1) fails++;
      foreach (o.nest[x, y]) if (o.nest[x][y] != x * 10 + y) fails++;
      if (!(o.bq.size() inside {[4:6]})) fails++;
      foreach (o.av[i]) if (o.av[i] != 4'(i + 1)) fails++;
      if (o.n != 7 || o.vec[2:0] != 3'b010) fails++;
    end
    if (seen.num() != 4) fails++;                                   // 3~6이 다 나온다
    // 다른 난수 변수와 같은 크기, 원소는 그 변수에 달려 있다
    repeat (10) begin
      if (!b.randomize()) fails++;
      if (b.d.size() != b.n || !(b.n inside {[2:4]})) fails++;
      foreach (b.d[i]) if (b.d[i] != i * b.n) fails++;
    end
    // with 절의 foreach와 size
    repeat (5) begin
      if (!o.randomize() with { foreach (bq[i]) bq[i] == i + k; bq.size() == 5; }) fails++;
      if (o.bq.size() != 5) fails++; foreach (o.bq[i]) if (o.bq[i] != i + k) fails++;
      k++;
    end
    // 풀 수 없으면 0을 돌려주고 배열은 그대로다 (18.6.1)
    u.a = '{7, 8};
    if (u.randomize()) fails++;
    if (u.a.size() != 2 || u.a[0] != 7 || u.a[1] != 8) fails++;
    // rand_mode를 끈 배열의 크기는 상태다
    b.d.rand_mode(0); b.d = '{1, 2, 3};
    if (b.randomize()) fails++;                                     // d[i] == i * n 을 맞출 수 없다
    b.c2.constraint_mode(0);
    if (!b.randomize() || b.n != 3 || b.d.size() != 3) fails++;
    // 검사만 하는 호출
    b.c2.constraint_mode(1);
    b.d = '{0, 3, 6}; b.n = 3; if (!b.randomize(null)) fails++;
    b.d = '{0, 3, 7}; if (b.randomize(null)) fails++;
    // std::randomize
    repeat (10) begin
      if (!std::randomize(loc, lq) with { loc.size() inside {[1:3]}; foreach (loc[i]) loc[i] inside {[5:6]}; lq.size() == loc.size() + 1; unique {lq}; }) fails++;
      if (!(loc.size() inside {[1:3]}) || lq.size() != loc.size() + 1) fails++;
      foreach (loc[i]) if (!(loc[i] inside {[5:6]})) fails++;
      foreach (lq[i]) foreach (lq[j]) if (i != j && lq[i] == lq[j]) fails++;
    end
    $display("%p %p", o.nest, o.av);
    $display("fails=%0d", fails);
  end
endmodule
