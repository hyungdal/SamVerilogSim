// 7.3.2: void 멤버는 tagged union에서만 된다
module t; typedef union { void a; int b; } u; u x; endmodule
