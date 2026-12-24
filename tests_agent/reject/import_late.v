// 26.3: import로 쓴 이름을 나중에 선언
package p; int x; endpackage
module t; import p::*; int y = x; int x; endmodule
