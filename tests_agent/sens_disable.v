// @* 감시 목록에서 블록이 스스로 쓰는 변수 빼기, 함수 안의 disable, static 함수의 중첩 호출
module top;
  reg [3:0] a, b, c, d; integer i; integer n1 = 0, n2 = 0;
  always @* begin for (i = 0; i < 4; i = i + 1) b[i] = a[i]; n1 = n1 + 1; end
  always @* begin for (i = 0; i < 4; i = i + 1) d[i] = c[i]; n2 = n2 + 1; end
  reg q1, q2, q0; always @* begin q1 <= q0; q2 <= q1; end
  function [31:0] pow2(input [5:0] x); begin:body pow2 = 1; forever begin:loop if (x == 0) disable body; pow2 = 2 * pow2; x = x - 1; disable loop; pow2 = 0; end end endfunction
  function [15:0] add(input [15:0] p, input [15:0] q); add = p + q; endfunction
  localparam V = pow2(8); integer k, hit;
  initial begin
    a = 5; q0 = 1; #1 c = 6; #1 $display("%b %b %b%b", b, d, q1, q2);
    $display("%0d %0d %0d", V, pow2(5), add(1, add(4, add(2, 3))));
    hit = 0; begin : outer for (k = 0; k < 10; k = k + 1) begin : inner if (k == 3) disable inner; if (k == 6) disable outer; hit = hit + 1; end end $display("k=%0d hit=%0d", k, hit);
    fork : fk begin #5 $display("never"); end begin #2 disable fk; end join $display("t=%0t", $time);
  end
endmodule
