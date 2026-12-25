// 18.4: packed 구조체의 멤버에는 rand를 붙일 수 없다
typedef struct packed { rand bit a; bit b; } s_t;
module t; s_t s; endmodule
