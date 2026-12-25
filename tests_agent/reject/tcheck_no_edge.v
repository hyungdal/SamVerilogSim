// args: -gspecify
// $width의 기준은 에지가 있어야 한다(31.4.4)
module t(input c); specify $width(c, 5); endspecify endmodule
