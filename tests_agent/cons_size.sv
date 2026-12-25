// 배열 크기 제약의 구석 (18.5.8.1, 18.4): 크기를 쓴 제약이 원소도 볼 때, 크기 제약이 없을 때, 연관 배열, $size, 위쪽이 열린 크기
class C;
  rand int a[];
  rand bit [3:0] av[int];
  rand bit [3:0] n;
  constraint c1 { a[0] < a.size(); }                       // 크기 제약이 따로 없다: 크기는 그대로다
  constraint c2 { av.num() == n; av.exists(5) -> n > 1; }  // 연관 배열은 크기를 바꾸지 않는다: num()과 exists()는 상태다
  constraint c3 { foreach (a[i]) a[i] < a.size() + i; }    // foreach 안에서 그 배열의 size()는 상태다
endclass
class D;
  rand int a[];
  constraint c { $size(a) == 3; foreach (a[i]) a[i] == $size(a) - i; }
endclass
class E;
  rand byte q[$];
  rand int unsigned lim;
  constraint c { q.size() > 3; lim == q.size(); }          // 위쪽이 열려 있다: 큰 배열을 만들지 않는다
endclass
class F;
  rand bit [3:0] d[];
  constraint c { d.size() == 2 -> d[1] == 5; d.size() inside {[1:2]}; d.size() == 1 -> d[0] == 9; }   // 한 제약이 크기와 원소를 함께 본다
endclass
module t;
  C o = new; D d = new; E e = new; F f = new; int fails = 0, one = 0, two = 0;
  initial begin
    o.a = new[3]; o.av[5] = 1; o.av[9] = 2;
    repeat (5) begin
      if (!o.randomize()) fails++;
      if (o.a.size() != 3 || !(o.a[0] < 3) || o.n != 2 || o.av.num() != 2) fails++;
      foreach (o.a[i]) if (!(o.a[i] < 3 + i)) fails++;
    end
    repeat (3) begin if (!d.randomize()) fails++; if (d.a.size() != 3 || d.a[0] != 3 || d.a[2] != 1) fails++; end
    repeat (5) begin if (!e.randomize()) fails++; if (!(e.q.size() inside {[4:10000]}) || e.lim != e.q.size()) fails++; end
    repeat (20) begin
      if (!f.randomize()) fails++;
      if (f.d.size() == 1 && f.d[0] == 9) one++; else if (f.d.size() == 2 && f.d[1] == 5) two++; else fails++;
    end
    if (!one || !two) fails++;
    $display("fails=%0d", fails);
  end
endmodule
