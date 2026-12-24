// args: -g2012
// 없는 parameter에 defparam
module m; endmodule
module t; defparam u.g = 3; m u(); endmodule
