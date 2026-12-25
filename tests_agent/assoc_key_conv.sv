// 연관 배열의 인덱스는 키 형으로 바뀐다(7.8.2 이하: 대입처럼 좁은 부호 없는 값은 0으로 늘린다).
module t;
  int h[int]; byte hb[byte]; int hu[bit [3:0]]; int fails = 0;
  bit [1:0] x = 2; bit signed [1:0] sx = -2; bit [7:0] big = 8'd200; int k;
  initial begin
    h[x]++; h[sx] = 5; h[x] += 2;
    if (h.num() != 2 || !h.exists(2) || !h.exists(-2) || h[2] != 3 || h[x + 0] != 3 || h[sx] != 5 || !h.exists(x) || !h.exists(sx)) begin fails++; $display("h=%p", h); end
    if (!h.first(k) || k != -2 || !h.next(k) || k != 2) begin fails++; $display("first/next k=%0d", k); end
    h.delete(x); if (h.num() != 1 || h.exists(2)) begin fails++; $display("after delete h=%p", h); end
    hb[big] = 1; hb[x] = 2;            // 200은 byte로 -56
    if (!hb.exists(-56) || !hb.exists(2) || hb.exists(200) != 1 || hb.num() != 2) begin fails++; $display("hb=%p", hb); end
    hu[sx] = 7; hu[x] = 8;             // -2는 4비트 부호 없는 키로 14
    if (!hu.exists(14) || hu[14] != 7 || hu[2] != 8 || hu.num() != 2) begin fails++; $display("hu=%p", hu); end
    $display("fails=%0d", fails);
  end
endmodule
