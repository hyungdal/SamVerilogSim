// 난수 변수로 고르는 원소·비트, 배열 축약 메서드 (18.5.8.2), unique (18.5.5)
class Item; rand bit [3:0] x; endclass
class A;
  rand bit [7:0] arr[5];
  rand bit [2:0] i, j;
  rand bit [7:0] v;
  rand bit [2:0] bi;
  rand Item it[3];
  rand bit [1:0] oi;
  rand bit [3:0] m[2:3][1:2];
  rand bit [1:0] r, c;
  int st[4] = '{5, 6, 7, 8};
  rand bit [1:0] si;
  constraint c1 { arr[i] == 15; arr[j] == 200; i < 5; j < 5; }          // 인덱스가 난수다. 범위를 벗어난 인덱스는 해가 아니다
  constraint c2 { v[bi] == 1; v[bi +: 2] == 2'b01; }                     // 난수로 고르는 비트와 부분 선택
  constraint c3 { it[oi].x == 7; foreach (it[k]) it[k].x >= 2; }         // 난수로 고르는 객체의 멤버
  constraint c4 { m[r][c] == 9; foreach (m[a, b]) (a != r || b != c) -> m[a][b] < 9; }
  constraint c5 { st[si] == 7; }                                         // 상태 배열을 난수로 고른다
  function new; foreach (it[k]) it[k] = new; endfunction
endclass
class R;
  rand bit [3:0] u[6];
  rand bit [2:0] p, q, r;
  rand bit [7:0] s[];
  rand int unsigned w[4];
  rand bit [3:0] part[8];
  rand bit [3:0] z;
  constraint c1 { unique {u}; unique {p, q, r}; unique {part[2:5], z}; }
  constraint c2 { s.size() inside {[2:5]}; foreach (s[k]) s[k] inside {[1:9]}; s.sum() with (int'(item)) == 20; }   // 크기 2로는 풀 수 없다: 다른 크기를 고른다
  constraint c3 { foreach (w[k]) w[k] < 100; w.sum() == 150; w.xor() with (item & 1) == 0; w.and() with (item | 6) != 6; }
  constraint c4 { u.sum() with (item.index < 2 ? int'(item) : 0) == 9; u.product() with (item == 0 ? 0 : 1) == 1; u.or() == 4'hf; }
endclass
class E; rand bit [1:0] e[5]; constraint c { unique {e}; } endclass          // 값은 4가지뿐이다
module t;
  A o = new; R x = new; E e = new; int fails = 0, sizes[int];
  initial begin
    repeat (30) begin
      if (!o.randomize()) fails++;
      if (!(o.i < 5 && o.j < 5 && o.arr[o.i] == 15 && o.arr[o.j] == 200)) fails++;
      if (!(o.v[o.bi] == 1 && o.v[o.bi +: 2] == 2'b01)) fails++;
      if (o.it[o.oi].x != 7) fails++; foreach (o.it[k]) if (o.it[k].x < 2) fails++;
      if (o.m[o.r][o.c] != 9) fails++; foreach (o.m[a, b]) if ((a != o.r || b != o.c) && o.m[a][b] >= 9) fails++;
      if (o.si != 2) fails++;
    end
    repeat (30) begin
      if (!x.randomize()) fails++;
      foreach (x.u[a]) foreach (x.u[b]) if (a != b && x.u[a] == x.u[b]) fails++;
      if (x.p == x.q || x.q == x.r || x.p == x.r) fails++;
      for (int a = 2; a <= 5; a++) begin if (x.part[a] == x.z) fails++; for (int b = a + 1; b <= 5; b++) if (x.part[a] == x.part[b]) fails++; end
      if (!(x.s.size() inside {[3:5]}) || x.s.sum() with (int'(item)) != 20) fails++; sizes[x.s.size()] = 1;
      foreach (x.s[k]) if (!(x.s[k] inside {[1:9]})) fails++;
      if (x.w.sum() != 150 || (x.w.xor() with (item & 1)) != 0 || (x.w.and() with (item | 6)) == 6) fails++;
      foreach (x.w[k]) if (x.w[k] >= 100) fails++;
      if (x.u[0] + x.u[1] != 9 || x.u.or() != 4'hf) fails++; foreach (x.u[k]) if (x.u[k] == 0) fails++;
    end
    if (sizes.num() != 3) fails++;
    if (e.randomize()) fails++;                // 다섯 개가 서로 다를 수 없다
    if (!o.randomize() with { arr.sum() with (int'(item)) == 215; }) fails++;
    if (o.arr.sum() with (int'(item)) != 215) fails++;
    $display("fails=%0d", fails);
  end
endmodule
