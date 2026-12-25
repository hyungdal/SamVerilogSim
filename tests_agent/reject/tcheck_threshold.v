// args: -gspecify
// notifier 앞에 threshold가 있어야 한다(31.4.4)
module t(input c); reg n; specify $width(posedge c, 5, , n); endspecify endmodule
