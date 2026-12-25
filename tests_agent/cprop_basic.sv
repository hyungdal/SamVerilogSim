// 매개변수 클래스의 속성을 클래스 밖에서 읽고 쓰기: 기본 동작 (8.25, 8.5).
// 메서드를 부르기 전에 밖에서 먼저 건드려도 선언된 자리의 속성이어야 한다.
class C #(int K = 1);
  bit [15:0] a[3];
  int unsigned top;
  byte tag;
  function string show; return $sformatf("%p %0d %0d", a, top, tag); endfunction
endclass
class D #(int W = 4, int N = 2);
  logic [W-1:0] v;
  int cnt;
  logic [W-1:0] arr[N];
  function string show; string s = $sformatf("%h %0d", v, cnt); foreach (arr[i]) s = {s, $sformatf(" %h", arr[i])}; return s; endfunction
endclass
module t;
  C #(1) c1 = new;
  C #(2) c2 = new;
  C c0 = new;         // 기본값: C#(1)과 같은 특수화
  D #(8, 3) d = new;
  D #(.N(1)) e = new;
  int fails = 0;
  task automatic chk(string what, string got, string want);
    if (got != want) begin fails++; $display("FAIL %s: got '%s' want '%s'", what, got, want); end
    else $display("ok   %s: %s", what, got);
  endtask
  initial begin
    // 쓰지 않고 읽으면 기본값
    chk("c1 fresh top", $sformatf("%0d", c1.top), "0");
    chk("c1 fresh a", $sformatf("%p", c1.a), "'{0, 0, 0}");
    chk("d fresh v", $sformatf("%b", d.v), "xxxxxxxx");
    // 마지막 속성에 쓰면 앞의 속성은 그대로다
    c1.top = 7;
    chk("c1 after top", c1.show(), "'{0, 0, 0} 7 0");
    chk("c1.top", $sformatf("%0d", c1.top), "7");
    c1.tag = -3; c1.a[1] = 16'habcd;
    chk("c1 after tag,a", c1.show(), "'{0, 43981, 0} 7 -3");
    chk("c1.a outside", $sformatf("%p", c1.a), "'{0, 43981, 0}");
    // 다른 특수화는 속성을 따로 가진다
    c2.top = 100; c2.a[2] = 9;
    chk("c2", c2.show(), "'{0, 0, 9} 100 0");
    chk("c1 untouched", c1.show(), "'{0, 43981, 0} 7 -3");
    c0.tag = 5;
    chk("c0", c0.show(), "'{0, 0, 0} 0 5");
    // 폭과 배열 크기가 매개변수에 달린 속성
    d.cnt = 42; d.v = 8'h5a; d.arr[2] = 8'hff; d.arr[0] = 8'h01;
    chk("d", d.show(), "5a 42 01 xx ff");
    chk("d outside", $sformatf("%h %0d %h", d.v, d.cnt, d.arr[2]), "5a 42 ff");
    e.arr[0] = 4'hc; e.cnt = -1;
    chk("e", e.show(), "x -1 c");
    chk("e $bits", $sformatf("%0d %0d", $bits(e.v), $size(e.arr)), "4 1");
    if (fails == 0) $display("PASS"); else $display("FAILED %0d", fails);
  end
endmodule
