// %u, %z가 아닌 변환의 아주 큰 폭: 폭이 넘쳐 음수가 되지 않고 "입력 끝까지"로 읽는다.
module top;
  integer r, i, j;
  reg [63:0] h;
  reg [8*12:1] s;
  real x;
  initial begin
    i = 0; r = $sscanf("12345 678", "%4294967294d", i); $display("d max-1: %0d %0d", r, i);
    i = 0; r = $sscanf("-987 6", "%4294967295d", i); $display("d max: %0d %0d", r, i);
    i = 0; r = $sscanf("4711", "%99999999999999999999999d", i); $display("d beyond u64: %0d %0d", r, i);
    i = 0; j = 0; r = $sscanf("31 42", "%2147483648d %4294967296d", i, j); $display("d two: %0d %0d %0d", r, i, j);
    h = 0; r = $sscanf("dead_beef zz", "%5000000000h", h); $display("h: %0d %h", r, h);
    h = 0; r = $sscanf("1010x", "%4294967294b", h); $display("b: %0d %b", r, h[4:0]);
    h = 0; r = $sscanf("777", "%3000000000o", h); $display("o: %0d %o", r, h[8:0]);
    s = 0; r = $sscanf("hello world", "%4294967294s", s); $display("s: %0d '%0s'", r, s);
    x = 0; r = $sscanf("2.5e1 ", "%4294967294f", x); $display("f: %0d %0.2f", r, x);
    // 작은 폭은 그대로 폭만큼만
    i = 0; j = 0; r = $sscanf("123456", "%2d%3d", i, j); $display("small: %0d %0d %0d", r, i, j);
  end
endmodule
