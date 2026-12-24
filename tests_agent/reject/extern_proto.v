// 8.24: 원형과 다른 정의
class C; extern function int f(int a); endclass
function int C::f(byte a); return a; endfunction
module t; endmodule
