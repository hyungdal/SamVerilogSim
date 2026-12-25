// 매개변수 클래스의 속성을 밖에서 읽고 쓰기: 다른 기능과의 조합.
// randomize() with의 밖에서 준 값, rand_mode, 속성을 기다리는 wait와 이벤트 속성, 담긴 객체의 사슬,
// 구조체 속성의 멤버와 비트 선택, 속성을 task의 ref/output 인자로 넘기기, 모듈 parameter로 만든 특수화.
typedef struct packed { logic [3:0] hi; logic [3:0] lo; } nib_t;
class Inner #(int W = 8); bit [W-1:0] v; int n; function int getn; return n; endfunction endclass
class Box #(int W = 8);
  int pad;
  rand bit [W-1:0] x;
  rand bit [W-1:0] y;
  nib_t s;
  Inner #(W) in;
  event ev;
  int done;
  constraint c { x < y; }
  function new; in = new; endfunction
  function string show; return $sformatf("%0d %0d %0d %h %0d %0d %0d", pad, x, y, s, in.v, in.n, done); endfunction
endclass
module t #(parameter int PW = 12);
  int fails = 0;
  task automatic chk(string what, string got, string want);
    if (got != want) begin fails++; $display("FAIL %s: got '%s' want '%s'", what, got, want); end
    else $display("ok   %s: %s", what, got);
  endtask
  task automatic setref(ref int r, input int v); r = v; endtask
  task automatic setout(output bit [5:0] o, input int v); o = v[5:0]; endtask
  Box #(6) b = new;
  Box #(PW) w = new;
  Box #(PW + 4) w2 = new;
  int k;
  initial begin
    // 담긴 객체의 사슬, 구조체 멤버, 비트 선택
    b.in.n = 3; b.in.v = 6'h2a; b.s.lo = 4'h9; b.s[7:4] = 4'h5; b.y[5] = 1; b.x[1:0] = 2'b11;
    chk("chain", b.show(), "0 3 32 59 42 3 0");
    chk("chain read", $sformatf("%0d %0d %h %b", b.in.getn(), b.in.v, b.s.hi, b.y[5:4]), "3 42 5 10");
    // 인자로 넘기기
    setref(b.pad, 17); setout(b.x, 100); setref(b.in.n, -4);
    chk("args", b.show(), "17 36 32 59 42 -4 0");
    // 값이 하나뿐인 제약으로 난수화
    k = 20;
    if (!b.randomize() with { y == k; x == y - 1; }) fails++;
    chk("rand with", $sformatf("%0d %0d %0d", b.x, b.y, b.pad), "19 20 17");
    b.x.rand_mode(0); b.x = 5;
    if (!b.randomize() with { y == x + 1; }) fails++;
    chk("rand_mode", $sformatf("%0d %0d %0d", b.x, b.y, b.x.rand_mode()), "5 6 0");
    b.y.rand_mode(0); b.y = 2;
    chk("unsat", $sformatf("%0d %0d %0d", b.randomize(), b.x, b.y), "0 5 2");
    // 모듈 parameter로 만든 특수화
    w.y = 12'hfff; w.done = 1; w2.x = 16'hbeef;
    chk("PW", $sformatf("%0d %0d %s / %0d %0d", $bits(w.x), $bits(w2.x), w.show(), w2.x, w2.done), "12 16 0 0 4095 xx 0 0 1 / 48879 0");
    // 속성을 기다리는 스레드
    fork
      begin wait (b.done == 2); chk("wait", $sformatf("%0t %0d", $time, b.pad), "3 30"); b.done = 3; end
      begin @(b.ev); chk("event", $sformatf("%0t %0d", $time, b.done), "5 3"); b.pad = 31; end
    join_none
    #3 b.pad = 30; b.done = 2;
    #2 -> b.ev;
    #1 chk("after", b.show(), "31 5 2 59 42 -4 3");
    if (fails == 0) $display("PASS"); else $display("FAILED %0d", fails);
  end
endmodule
