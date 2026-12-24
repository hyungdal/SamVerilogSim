// 25.9: virtual interface에는 ==와 !=만 있다
interface i; endinterface
module t; i x(); virtual i v = x; initial $display(v === x); endmodule
