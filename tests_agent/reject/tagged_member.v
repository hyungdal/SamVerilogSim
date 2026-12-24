// 11.9: tagged 식의 멤버 이름은 그 union에 있어야 한다
module t; typedef union tagged { void a; int b; } u; u x; initial x = tagged c 3; endmodule
