// 상수식도 문맥의 부호와 폭을 따른다. x가 든 범위 선택은 읽으면 x, 쓰면 효과 없음
module t;
  reg [7:0] v = 8'ha5; reg one = 1; reg [3:0] q;
  initial begin
    $display("%b %b", ($signed(3'b110) >>> 1) === 3'b111, ($signed(3'b110) >>> one) === 3'b111);
    $display("%b %b", ($signed(3'b110) >>> 1) === 3'sb111, -4'sd4 / 4'd2 == 4'd6);
    $display("%0d %0d", (-8'sd8 >>> 1) + 8'd0, (-8'sd8 >>> 1) + 8'sd0);
    q = v[1'bx:0]; $display("%b", q); v[1'bx:0] = 0; $display("%h", v);
  end
endmodule
