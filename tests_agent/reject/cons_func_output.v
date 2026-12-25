// 18.5.12: 제약에 쓰는 함수는 output, inout, ref 인자를 가질 수 없다
class C; rand bit [3:0] x, y;
  function automatic int f(int v, output int w); w = v; return v + 1; endfunction
  constraint c { y == f(3, x); }
endclass
module t; C c = new; initial $display("%0d", c.randomize()); endmodule
