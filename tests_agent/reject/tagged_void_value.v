// 11.9: void 멤버에는 값을 줄 수 없다
module t; typedef union tagged { void a; int b; } u; u x; initial x = tagged a 3; endmodule
