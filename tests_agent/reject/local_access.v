// 8.18
class A; local int x; endclass
module t; A a = new; initial a.x = 1; endmodule
