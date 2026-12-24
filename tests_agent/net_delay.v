// net 선언 대입의 지연, 변수 지연, 게이트의 상승/하강 지연, 짧은 펄스 제거
module t;
  reg a = 0; integer d = 3; reg [3:0] v = 0;
  wire #d w1 = a; wire #(2, 4) w2 = ~a; wire [3:0] #1 w3 = v + 1;
  buf #(d + 1) g1(b1, a); bufif1 #(1, 2, 3) g2(b2, a, w2);
  always #1 if ($time > 8 && $time < 60) $strobe("%0t %b %b %b %b %b", $time, w1, w2, w3, b1, b2); else if ($time > 60) $finish(0);
  initial begin
    #10 a = 1; v = 5; #10 d = 1; a = 0; #10 a = 1; #2 a = 0; #10 v = 9; a = 1; #1 a = 0;
  end
endmodule
