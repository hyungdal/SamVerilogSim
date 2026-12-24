// 11.9: tagged가 아닌 union에는 tagged 식을 쓸 수 없다
module t; typedef union { int a; int b; } u; u x; initial x = tagged b 3; endmodule
