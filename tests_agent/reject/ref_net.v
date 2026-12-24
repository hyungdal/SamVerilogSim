// 13.5.2: net은 ref 인자로 줄 수 없다
module t; wire int w = 1; function automatic void f(ref int x); endfunction initial f(w); endmodule
