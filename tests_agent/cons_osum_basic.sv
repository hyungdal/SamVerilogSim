// 객체 배열의 `sum() with (item.속성)` 기본 동작: 그 객체의 첫 randomize()부터 풀려야 한다.
// 전에는 with 절을 원소에 묶지 않은 채 item의 지난 값(처음에는 null)으로 난수 여부를 봐서, 첫 호출에서 item.v를 상태(0)로 보고 실패했다.
// 고정 배열, 동적 배열, 큐, 같은 클래스의 두 번째 객체, 원소 16개, 호출마다 답이 달라지는지를 본다.
class It; rand bit [7:0] v; endclass
class Fx;
  rand It o[4]; int t = 100;
  constraint c { o.sum() with (int'(item.v)) == t; }
  function new; foreach (o[i]) o[i] = new; endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
class Dy;
  rand It o[]; int t = 345;
  constraint c { o.sum() with (int'(item.v)) == t; }
  function new(int n); o = new[n]; foreach (o[i]) o[i] = new; endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
class Qu;
  rand It o[$]; int t = 7;
  constraint c { o.sum() with (int'(item.v)) == t; }
  function new; repeat (5) begin It x = new; o.push_back(x); end endfunction
  function int sum(); int s = 0; foreach (o[i]) s += o[i].v; return s; endfunction
endclass
module m;
  Fx f = new, f2; Dy d = new(3), d16 = new(16); Qu q = new; int r, bad, same; bit [31:0] prev, cur;
  initial begin
    r = f.randomize(); $display("fixed first: r=%0d sum=%0d", r, f.sum());
    bad = 0; same = 0; prev = {f.o[0].v, f.o[1].v, f.o[2].v, f.o[3].v};
    repeat (20) begin r = f.randomize(); if (!r || f.sum() != 100) bad++; cur = {f.o[0].v, f.o[1].v, f.o[2].v, f.o[3].v}; if (cur == prev) same++; prev = cur; end
    $display("fixed next 20: bad=%0d varies=%0d", bad, same < 10);
    f2 = new; f2.t = 513; r = f2.randomize(); $display("second object first: r=%0d sum=%0d", r, f2.sum());
    r = d.randomize(); $display("dynamic first: r=%0d sum=%0d", r, d.sum());
    r = q.randomize(); $display("queue first: r=%0d sum=%0d", r, q.sum());
    d16.t = 1000; r = d16.randomize(); $display("sixteen first: r=%0d sum=%0d", r, d16.sum());
    bad = 0; repeat (10) begin r = d16.randomize(); if (!r || d16.sum() != 1000) bad++; end $display("sixteen next 10: bad=%0d", bad);
  end
endmodule
