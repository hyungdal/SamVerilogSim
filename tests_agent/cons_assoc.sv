// 제약 안의 연관 배열 난수 인덱스(18.5.8, 7.8): 있는 키 가운데서 고른다. 없는 키를 가리키는 해는 없다(x로 본다).
class A;
  int am[int];                       // 상태 배열
  rand bit [3:0] i;
  rand int j;
  constraint c1 { am[i] == 3; }      // i는 int로 바뀌므로 0으로 늘린다(7.8.2)
  constraint c2 { am[j] == 7; }      // 음수 키
endclass
class B;                             // 난수 원소: 인덱스와 원소를 함께 푼다
  rand bit [7:0] rm[bit signed [2:0]];
  rand bit [3:0] i;
  rand bit [1:0] k;
  constraint c1 { rm[i] == 8'd200; rm[k] < 10; foreach (rm[q]) rm[q] != 0; }   // i는 3비트 부호 있는 키로 잘린다
endclass
class C;                             // 넓은 키, 키 형이 없는 배열, 4값 인덱스, 구조체·객체 원소
  typedef struct packed { bit [3:0] hi, lo; } pair_t;
  bit [3:0] wide[bit [79:0]];
  int wild[*];
  pair_t ps[int];
  rand bit [79:0] w;
  rand bit [5:0] u;
  rand logic [2:0] l;
  rand bit [2:0] p;
  constraint c1 { wide[w] == 4'd9; wild[u] == 5; ps[l].lo == 4'd2; ps[p][7:4] == 4'd6; }
endclass
class D;                             // 고를 키가 없다
  int am[int];
  rand bit [1:0] i;
  rand bit [3:0] other;
  constraint c1 { am[i] > 0; }
  constraint c2 { other < 3; }
endclass
class E;                             // 상태 인덱스가 없는 키를 가리킨다: 다른 배열의 범위 밖 상태 인덱스처럼 읽은 값(기본값 0, 7.8.6)을 쓰고, 원소는 생기지 않는다
  int am[int];
  rand bit [3:0] rm[int];
  int k = 5;
  rand bit [3:0] x;
  constraint c1 { x == am[k] + rm[k]; }
endclass
class F;                             // 배열의 배열, 연관 배열의 원소인 고정 배열, 인덱스끼리의 관계
  int g[int][2];
  rand bit [3:0] nest[string][int];
  rand bit [2:0] a, b;
  constraint c1 { g[a][b] == 4; nest["x"][a + b] == 4'd11; nest["y"][b] == nest["x"][a + b] - 1; a != 3; }
endclass
class G;                             // 난수 인덱스로 고른 배열 안의 연관 배열, 인덱스 식에 낀 x
  int fa[2][int];
  int am[int];
  logic [1:0] sx = 2'b00;
  rand bit r;
  rand bit [2:0] i, m;
  constraint c1 { fa[r][i] == 1; }
  constraint c2 { am[m ^ sx] == 1; }
endclass
module t;
  G g = new; int seenG[int];
  A a = new; B b = new; C c = new; D d = new; E e = new; F f = new; int fails = 0;
  int seenA[int], seenB[int], seenF[int];
  initial begin
    a.am[1] = 3; a.am[9] = 3; a.am[2] = 5; a.am[-7] = 3; a.am[-3] = 7; a.am[1 << 20] = 7; a.am[4] = 7;
    repeat (60) begin
      if (!a.randomize()) fails++;
      if (!(a.i inside {1, 9}) || !(a.j inside {-3, 1 << 20, 4})) begin fails++; $display("A: i=%0d j=%0d", a.i, a.j); end
      seenA[a.i * 3 + (a.j < 0 ? 0 : a.j == 4 ? 1 : 2)]++;
    end
    if (seenA.num() != 6) begin fails++; $display("A: %0d of 6 combinations", seenA.num()); end
    if (a.am.num() != 7) begin fails++; $display("A: am has %0d elements", a.am.num()); end

    b.rm[-4] = 0; b.rm[-1] = 0; b.rm[1] = 0; b.rm[3] = 0;
    repeat (60) begin
      if (!b.randomize()) fails++;
      // i의 아래 3비트가 키다: -4(4, 12), -1(7, 15), 1(1, 9), 3(3, 11). k는 0으로 늘려 1이나 3만 된다
      if (!(b.i[2:0] inside {4, 7, 1, 3}) || !(b.k inside {1, 3}) || b.rm[b.i] != 200 || !(b.rm[b.k] inside {[1:9]}) || b.rm.num() != 4) begin fails++; $display("B: i=%0d k=%0d rm=%p", b.i, b.k, b.rm); end
      foreach (b.rm[q]) if (b.rm[q] == 0) fails++;
      seenB[b.i]++;
    end
    if (seenB.num() < 5) begin fails++; $display("B: only %0d index values", seenB.num()); end

    c.wide[80'h1_0000_0000_0000_0003] = 9; c.wide[80'h3] = 4; c.wide[80'h1_0000_0000_0000_0000] = 9; c.wide[80'h7] = 1;
    c.wild[40] = 5; c.wild[41] = 6; c.wild[5] = 5;
    c.ps[2] = 8'h62; c.ps[5] = 8'h72; c.ps[6] = 8'h61; c.ps[-2] = 8'h62;
    repeat (30) begin
      if (!c.randomize()) fails++;
      if (!(c.w inside {80'h1_0000_0000_0000_0003, 80'h1_0000_0000_0000_0000}) || !(c.u inside {40, 5}) || !(c.l inside {2, 5}) || !(c.p inside {2, 6})) begin fails++; $display("C: w=%h u=%0d l=%0d p=%0d", c.w, c.u, c.l, c.p); end
    end

    d.am[4] = 1; d.am[-1] = 1; d.am[2] = 0;
    if (d.randomize()) begin fails++; $display("D: solved with i=%0d", d.i); end
    d.am[3] = 2;
    if (!d.randomize() || d.i != 3 || d.other >= 3) begin fails++; $display("D: i=%0d", d.i); end

    e.am[4] = 1; e.rm[4] = 0;
    if (!e.randomize() || e.x != 0) begin fails++; $display("E: x=%0d with a missing key", e.x); end
    if (e.am.num() != 1 || e.rm.num() != 1) begin fails++; $display("E: am=%p rm=%p", e.am, e.rm); end
    e.k = 4;
    if (!e.randomize() || e.x != 1 + e.rm[4]) begin fails++; $display("E: x=%0d rm=%p", e.x, e.rm); end

    f.g[0] = '{4, 0}; f.g[3] = '{4, 4}; f.g[5] = '{1, 4}; f.g[6] = '{4, 4};
    f.nest["x"][0] = 0; f.nest["x"][1] = 0; f.nest["x"][6] = 0; f.nest["y"][0] = 0; f.nest["y"][1] = 0; f.nest["z"][7] = 0;
    repeat (40) begin
      if (!f.randomize()) fails++;
      // (a, b): g가 4인 곳은 (0,0), (5,1), (6,0), (6,1). nest["x"][a+b]가 있어야 하므로 a+b는 0, 1, 6. b는 nest["y"]의 키라 0이나 1
      if (!({f.a, f.b} inside {{3'd0, 3'd0}, {3'd5, 3'd1}, {3'd6, 3'd0}}) || f.nest["x"][f.a + f.b] != 11 || f.nest["y"][f.b] != 10) begin fails++; $display("F: a=%0d b=%0d nest=%p", f.a, f.b, f.nest); end
      seenF[f.a]++;
    end
    if (seenF.num() != 3) begin fails++; $display("F: %0d of 3", seenF.num()); end
    g.fa[0][1] = 1; g.fa[0][2] = 0; g.fa[1][2] = 1; g.fa[1][5] = 1; g.fa[1][1] = 0; g.am[0] = 1; g.am[1] = 1; g.am[2] = 1; g.am[3] = 1;
    repeat (40) begin
      if (!g.randomize()) fails++;
      if (!({g.r, g.i} inside {{1'b0, 3'd1}, {1'b1, 3'd2}, {1'b1, 3'd5}}) || g.m > 3) begin fails++; $display("G: r=%0d i=%0d m=%0d", g.r, g.i, g.m); end
      seenG[{g.r, g.i}]++;
    end
    if (seenG.num() != 3) begin fails++; $display("G: %0d of 3", seenG.num()); end
    g.sx = 2'b0x;                      // 인덱스에 x가 있으면 어느 원소도 아니다
    if (g.randomize()) begin fails++; $display("G: solved with an x in the index, m=%0d", g.m); end
    $display("fails=%0d", fails);
  end
endmodule
