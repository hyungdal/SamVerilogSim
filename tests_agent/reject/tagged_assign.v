// 7.3.2: tagged union에는 정수를 바로 대입할 수 없다
module t; typedef union tagged { void a; int b; } u; u x; initial x = 3; endmodule
