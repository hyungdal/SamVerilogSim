// 매개변수 클래스의 속성을 밖에서 읽고 쓰기: 상속과의 조합 (8.13, 8.25).
// 매개변수 클래스를 물려받은 클래스, 매개변수로 고른 기반 클래스, 기반 핸들로 본 속성, 같은 이름으로 가린 속성.
class Base; int b0; int b1; function string bshow; return $sformatf("%0d %0d", b0, b1); endfunction endclass
class P #(int K = 1) extends Base;      // 보통 클래스를 물려받은 매개변수 클래스
  int p0; int p1;
  function string pshow; return $sformatf("%s / %0d %0d", bshow(), p0, p1); endfunction
endclass
class Q #(int K = 1, int J = 2) extends P #(K + J);   // 매개변수 클래스를 물려받은 매개변수 클래스
  int q0;
  int p1;                                             // 기반의 p1을 가린다 (8.14)
  function string qshow; return $sformatf("%s / %0d %0d", pshow(), q0, p1); endfunction
endclass
class Leaf extends Q #(4, 5);           // 매개변수 클래스를 물려받은 보통 클래스
  int l0;
  function string lshow; return $sformatf("%s / %0d", qshow(), l0); endfunction
endclass
class Mix #(type B = Base) extends B;   // 기반 클래스가 형 매개변수
  int m0;
  function int getm; return m0; endfunction
endclass
module t;
  int fails = 0;
  task automatic chk(string what, string got, string want);
    if (got != want) begin fails++; $display("FAIL %s: got '%s' want '%s'", what, got, want); end
    else $display("ok   %s: %s", what, got);
  endtask
  Leaf lf = new;
  Q #(1) q = new;
  P #(3) p3;
  Base b;
  Mix #(P #(7)) mx = new;
  Mix mb = new;
  initial begin
    // 가장 깊은 속성부터 밖에서 쓴다
    lf.l0 = 50; chk("leaf l0", lf.lshow(), "0 0 / 0 0 / 0 0 / 50");
    lf.q0 = 40; lf.p1 = 41; chk("leaf q", lf.lshow(), "0 0 / 0 0 / 40 41 / 50");
    lf.p0 = 30; lf.b1 = 21; lf.b0 = 20; chk("leaf all", lf.lshow(), "20 21 / 30 0 / 40 41 / 50");
    chk("leaf read", $sformatf("%0d %0d %0d %0d %0d %0d", lf.b0, lf.b1, lf.p0, lf.p1, lf.q0, lf.l0), "20 21 30 41 40 50");
    // Q#(1)의 기반은 P#(3)이다. 기반 핸들로는 가려진 p1이 보인다
    q.p1 = 9; q.q0 = 8; q.b1 = 2;
    p3 = q; p3.p1 = 77; p3.p0 = 66;
    chk("q via base", q.qshow(), "0 2 / 66 77 / 8 9");
    chk("q read", $sformatf("%0d %0d", q.p1, p3.p1), "9 77");
    b = q; b.b0 = 1; chk("q via Base", $sformatf("%0d %0d %s", q.b0, p3.b0, b.bshow()), "1 1 1 2");
    // 형 매개변수로 고른 기반
    mx.m0 = 5; mx.p1 = 4; mx.b0 = 3;
    chk("mix P", $sformatf("%s / %0d", mx.pshow(), mx.getm()), "3 0 / 0 4 / 5");
    mb.m0 = 6; mb.b1 = 7;
    chk("mix Base", $sformatf("%s / %0d %0d", mb.bshow(), mb.getm(), mb.m0), "0 7 / 6 6");
    if (fails == 0) $display("PASS"); else $display("FAILED %0d", fails);
  end
endmodule
