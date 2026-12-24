// 스위치와 다중 드라이버의 강도
module t;
  reg d, g, h; wire n, p, c, w, q; tri1 pu; wire (weak0, weak1) wk = d; integer i;
  nmos (n, d, g); pmos (p, d, g); cmos (c, d, g, h);
  pullup (w); bufif1 (w, 1'b1, g); pmos (q, w, 1'b0); bufif0 (q, 1'b0, g);
  bufif1 (pu, d, g); bufif0 (strong0, highz1) o1(wk, 1'b0, g);
  initial begin
    #1 $display("%v %v %v %v %v %v %v", n, p, c, w, q, pu, wk);
    for (i = 0; i < 64; i = i + 1) begin
      {d, g, h} = {i[5] ? 1'bz : i[4] ? 1'bx : i[0], i[3] ? 1'bz : i[1], i[2]};
      #1 $display("%b%b%b: %v %v %v %v %v %v %v", d, g, h, n, p, c, w, q, pu, wk);
    end
  end
endmodule
