// 명시적 포트 이름의 중복
module m(.a(x), .a(y)); input x, y; endmodule
module t; m u(); endmodule
