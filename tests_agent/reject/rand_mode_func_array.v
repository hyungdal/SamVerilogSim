// 18.8: 함수로 쓴 rand_mode()는 원소 하나를 골라야 한다
class C; rand int x[2]; endclass
module t; C c = new; int i; initial i = c.x.rand_mode(); endmodule
