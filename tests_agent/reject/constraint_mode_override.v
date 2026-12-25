// 18.9: constraint_mode()는 내장 메서드라 재정의할 수 없다
class C; rand int x; function int constraint_mode(); return 1; endfunction endclass
module t; C c; endmodule
