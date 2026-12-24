// net 선언의 지연은 연속 대입의 지연에 더해진다 (28.16, 10.3.3). Icarus는 지원하지 않는다
module t;
  reg a = 0; wire #2 w; wire #(1, 3) v; assign #1 w = a; assign v = a;
  initial begin $monitor("%0t %b %b", $time, w, v); #10 a = 1; #10 a = 0; #10 $finish(0); end
endmodule
