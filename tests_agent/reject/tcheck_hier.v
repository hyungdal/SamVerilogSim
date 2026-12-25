// args: -gspecify
// 단자는 이 모듈의 신호여야 한다
module s; wire w; endmodule module t(input c); s u(); specify $setup(u.w, posedge c, 1); endspecify endmodule
