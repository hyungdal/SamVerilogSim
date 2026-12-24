// 자기 결정 문맥, 거듭제곱 부호, 범위 밖 비트 선택, case 폭 맞춤, 0번 반복, 파라미터 문자열
module top;
  parameter zero = 0;
  parameter fmt = "param string";
  reg [3:0] a; reg [5:0] b; reg [15:0] c; integer i, n; reg [31:0] u; reg signed [99:0] w; reg [2:0] s; reg [71:0] big;
  function integer f(input x); begin n = n + 1; f = n; end endfunction
  function [2:0] sel(input signed [2:0] v);
    case (v) 4'sb0100: sel = 1; 3'sb100: sel = 2; 2'sb10: sel = 3; default: sel = 4; endcase
  endfunction
  function integer quiet(input integer k); begin $display("must not print"); quiet = k + 1; end endfunction
  localparam Q = quiet(4);
  always @(s) case (s) 3'b000: $display("s0"); 3'b001: $display("s1"); 3'b010: $display("s2"); 3'bx11: $display("sx"); 3'bz11: $display("sz"); default: $display("sd"); endcase
  initial begin
    a = 4'hf; b = 10; c = {a ** b}; $display("%h", c); c = a ** b; $display("%h", c);
    big = 72'h123456789abcdef012; c = {big[3:0]} + 1; $display("%h", c);
    i = -1; i = 7'd10 + $signed(i >>> 1); $display("%0d", i);
    i = -2; u = 65; w = i ** u; $display("%0d", w);
    i = 40; $display("%b %b", zero[3], zero[i]); i = -1; $display("%b", zero[i]); i = 'bx; $display("%b", zero[i]);
    $display("%0d %0d %0d", sel(3'b100), sel(3'b110), sel(3'b001));
    n = 0; u = {{0{f(1)}}, f(1)}; $display("%0d %0d", u, n);
    $display(fmt); $display("%0d", Q);
    #1 s = 0; #1 s = 1; #1 s = 3'bx11; #1 s = 3'bz11; #1 s = 7;
  end
endmodule
