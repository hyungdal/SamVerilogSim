// 6.20.3: type enum 제한
module m #(parameter type enum T); endmodule
module t; m #(int) u(); endmodule
