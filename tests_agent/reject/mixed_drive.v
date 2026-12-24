// 6.5: 변수는 연속 대입과 절차적 대입을 함께 받을 수 없다
module t; logic a, b; assign a = b; initial a = 1; endmodule
