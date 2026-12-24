// 6.18: 타입은 계층 이름으로 부를 수 없다
module m; typedef int T; endmodule
module t; m u(); u.T x; endmodule
