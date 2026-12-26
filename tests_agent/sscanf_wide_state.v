// 큰 폭으로 실패한 호출 뒤에도 다음 호출이 제대로 되고, 폭 1073741824(2^30)는 "폭 없음"과 다르게 다뤄진다.
module top;
  reg [63:0] s8;
  reg [31:0] in, a, b;
  reg [8*4:1] c4;
  reg [7:0] c1;
  integer r, n;
  initial begin
    in = 32'h61626364; $sformat(s8, "%u%u", in, in);
    for (n = 0; n < 3; n = n + 1) begin
      a = 32'h0bad0bad;
      r = $sscanf(s8, "%4294967294u", a); $display("big %0d: %0d %h", n, r, a);
      r = $sscanf(s8, "%u", a); $display("plain %0d: %0d %h", n, r, a);
      r = $sscanf(s8, "%4294967294z", a); $display("bigz %0d: %0d %h", n, r, a);
      r = $sscanf(s8, "%32u%32u", a, b); $display("two %0d: %0d %h %h", n, r, a, b);
    end
    // 폭 2^30: %u는 대상 폭(32)이 아니라 2^30비트를 요구하므로 실패
    a = 32'h0bad0bad; r = $sscanf(s8, "%1073741824u", a); $display("2^30 u: %0d %h", r, a);
    // %c는 폭이 없으면 한 글자, 폭 2^30이면 입력 끝까지
    c1 = 0; r = $sscanf("wxyz", "%c", c1); $display("c none: %0d %0s", r, c1);
    c4 = 0; r = $sscanf("wxyz", "%1073741824c", c4); $display("c 2^30: %0d %0s", r, c4);
    c4 = 0; r = $sscanf("wxyz", "%4294967294c", c4); $display("c max-1: %0d %0s", r, c4);
    // 대입 억제(*)와 큰 폭
    a = 32'h0bad0bad; r = $sscanf(s8, "%*4294967294u%u", a); $display("sup: %0d %h", r, a);
    a = 0; r = $sscanf(s8, "%*32u%32u", a); $display("sup small: %0d %h", r, a);
  end
endmodule
