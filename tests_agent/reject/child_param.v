// args: -g2012
// 아래 인스턴스의 parameter로 상수식을 만들 수 없다
module s; parameter P = 3; endmodule
module t; localparam V = u.P; s u(); endmodule
