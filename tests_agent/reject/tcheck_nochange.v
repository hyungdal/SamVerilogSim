// args: -gspecify
// $nochange의 기준은 posedge나 negedge다(31.4.6)
module t(input c, d); specify $nochange(c, d, 0, 0); endspecify endmodule
