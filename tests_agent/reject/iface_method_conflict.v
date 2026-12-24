// 8.26.6.3: 서로 다른 특수화에서 온 메서드는 다른 메서드다
module t; interface class a #(type T = int); pure virtual function void f(T x); endclass interface class b extends a #(bit); endclass interface class c extends a #(string); endclass interface class d extends b, c; typedef int T; endclass d x; endmodule
