// 18.4: unpacked 구조체는 randc로 선언할 수 없다
typedef struct { rand int a; } s_t;
class C; randc s_t s; endclass
module t; C c; endmodule
