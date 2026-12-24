// 8.26.6.2: 두 interface class에서 온 같은 이름의 타입은 다시 선언해야 한다
module t; interface class a #(type T = int); endclass interface class b #(type T = int); endclass interface class c extends a, b; endclass c x; endmodule
