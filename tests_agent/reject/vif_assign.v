// 25.9: virtual interface는 연속 대입에 쓸 수 없다
interface i; logic a; endinterface
module t; i x(); virtual i v = x; wire w; assign w = v.a; endmodule
