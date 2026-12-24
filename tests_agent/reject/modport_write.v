// 25.5: modport의 입력에 쓰기
interface i; logic a; modport m(input a); endinterface
module s(i.m p); initial p.a = 1; endmodule
module t; i x(); s u(x); endmodule
