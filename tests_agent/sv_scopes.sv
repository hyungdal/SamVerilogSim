// 중첩 모듈, package export, 상수 함수의 static 변수, foreach 생략, 이름 붙은 반복문, soft union(2023은 따로), enum 범위
package a; typedef enum logic [0:1] {R, G, B} col; function automatic int sq(int x); return x * x; endfunction endpackage
package b; import a::*; export a::col, a::sq, a::B; localparam int k = sq(5); endpackage
module t;
  import b::*;
  int base = 7;
  module inner(input int i); initial #1 $display("inner %0d %0d", i, base); endmodule
  inner u(3);
  function int acc(int n); static int s; int r; s = 0; for (int i = 0; i < n; i++) s += i; r = s; return r; endfunction
  localparam int total = acc(5); int m[2][3][2]; col c; int sum;
  initial begin
    foreach (m[i, , j]) m[i][1][j] = i * 10 + j; foreach (m[i, j, k]) sum += m[i][j][k];
    $display("%0d %0d %0d", total, k, sum); c = B; c[0:1] = 2'b01; $display("%s %b", c.name(), c[0]);
    L: for (int i = 0; i < 3; i++) begin : body static int hits; hits++; if (i == 1) disable L; end
    $display("%0d", L.body.hits);
    chk: assert (sum == 22) else $display("bad"); a1: assert (sum == 0) $display("no"); else $display("fail %m");
  end
endmodule
