// args: -gspecify
// 모르는 타이밍 체크 이름
module t(input c, d); specify $setups(d, posedge c, 1); endspecify endmodule
