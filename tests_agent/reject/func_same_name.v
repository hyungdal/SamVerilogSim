// 13.4.1: 함수 이름과 같은 지역 변수
module t; function int f(); int f; return 1; endfunction initial $display(f()); endmodule
