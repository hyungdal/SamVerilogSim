// 6.5: 변수의 연속 드라이버는 하나뿐이다
module t; logic a, b; assign a = b; assign a = ~b; endmodule
