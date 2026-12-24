// 8.10
class A; int x; static function int f(); return x; endfunction endclass
module t; initial $display(A::f()); endmodule
