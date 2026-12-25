// args: -gspecify
// 에지 기술자가 아니다(31.5)
module t(input c, d); specify $setup(d, edge [00] c, 1); endspecify endmodule
