// 11.9: void가 아닌 멤버에는 값이 있어야 한다
module t; typedef union tagged { void a; int b; } u; u x; initial x = tagged b; endmodule
