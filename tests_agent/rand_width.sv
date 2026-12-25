// rand 변수의 폭 (IEEE 1800-2017 18.4): 1비트부터 64비트를 넘는 벡터까지 모든 비트가 고르게 바뀌고, randc는 값을 다 지난다.
class W;
  rand bit b1; rand logic [63:0] w64; rand logic [64:0] w65; rand bit [127:0] w128; rand integer ig; rand time tm; rand byte by; rand bit [32:0] w33;
  randc bit c1; randc bit [63:0] c64; randc byte cb;
endclass
module top;
  W w; bit s0, s1; bit [64:0] or65, and65; bit [127:0] or128, and128; bit [63:0] or64; bit [32:0] or33; int i; bit bad; bit [255:0] seen; bit dup;
  initial begin
    w = new; and65 = '1; and128 = '1;
    repeat (200) begin void'(w.randomize()); if (w.b1) s1 = 1; else s0 = 1; or65 |= w.w65; and65 &= w.w65; or128 |= w.w128; and128 &= w.w128; or64 |= w.w64; or33 |= w.w33;
      if (^w.ig === 1'bx || ^w.tm === 1'bx || $bits(w.w65) != 65) bad = 1; end
    $display("1-bit both %b%b; all bits toggle: %b %b %b %b; bad %b", s0, s1, &or65 && !(|and65), &or128 && !(|and128), &or64, &or33, bad);
    w = new; for (i = 0; i < 256; i++) begin void'(w.randomize(cb)); if (seen[{w.cb}]) dup = 1; seen[{w.cb}] = 1; end $display("randc byte all %b dup %b", &seen, dup);
    w = new; dup = 0; for (i = 0; i < 6; i += 2) begin bit a, b; void'(w.randomize(c1)); a = w.c1; void'(w.randomize(c1)); b = w.c1; if (a == b) dup = 1; end $display("randc 1-bit dup %b", dup);
  end
endmodule
