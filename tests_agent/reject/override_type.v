// 8.20: 반환 타입이 다른 재정의
class A; virtual function int f(); return 1; endfunction endclass
class B extends A; virtual function byte f(); return 1; endfunction endclass
module t; B b = new; endmodule
