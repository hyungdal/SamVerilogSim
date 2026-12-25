// args: -g2012 -gspecify -ginterconnect
// SDF의 INTERCONNECT와 PORT(32.4.4): load 포트에 지연을 준다. 아래·위로 가는 연결, 비트 선택, 펄스 제거, 강도, INCREMENT,
// 다른 net의 source(경고하고 그래도 적용), 없는 포트의 오류, load 쪽 모듈의 정밀도, x와 z 전이, 바깥 net과 합친 output
`timescale 1ps/1ps
module drv(input d, output q); assign q = d; endmodule
module ld(input i, output o); assign o = i; endmodule
module gbuf(input a, output y); buf (y, a); specify (a => y) = 0; endspecify endmodule
module blk(input a, output y); wire w; gbuf u0(a, w), u1(w, y); endmodule          // a -> u0.a는 아래로, u1.y -> y는 위로 가는 연결
module vdrv(input [1:0] d, output [5:4] q); assign q = d; endmodule
module vld(input [0:1] i, output a, b); assign a = i[0]; assign b = i[1]; endmodule  // i[0]이 높은 비트
module wld(input [3:0] i, output [3:0] o); assign o = i; endmodule
module wdrv(input d, en, output q); assign (weak1, weak0) q = d; assign q = en ? d : 1'bz; endmodule
module iold(inout x, output o); buf (o, x); endmodule
`timescale 1ns/10ps
module cld(input i, output o); assign o = i; endmodule                              // 정밀도가 10ps인 load
`timescale 1ps/1ps
module leaf(input a, output y); assign y = a; endmodule
module mid(input a, output y); wire w; leaf l(a, w), k(w, y); endmodule             // k.y는 mid의 포트 y와 합쳐진다
module deep(input a, output y); mid m(a, y); endmodule                              // m.y도 deep의 포트 y와 합쳐진다
module bid(output y, input en, d); bufif1 (y, d, en); reg seen; always @(y) seen = y; endmodule   // output을 안에서 읽는다
module t;
  reg A = 0, P = 0, X = 0, S = 0, SE = 0, E = 0, EE = 0, BD = 0, BE = 0; reg [1:0] D = 0; reg [3:0] N = 0;
  wire Y, pn, po, qo, p1o, p2o, co, xn, xo, sw, so, va, vb, jy, bw, io; wire [1:0] bus; wire [3:0] wo;
  blk b0(A, Y);
  drv pd(P, pn); ld p0(pn, po), q0(pn, qo), p1(pn, p1o), p2(pn, p2o); cld c0(pn, co); iold i0(pn, io);
  vdrv vd(D, bus); vld v0(bus, va, vb); wld w0(N, wo);
  drv xd(X, xn); ld x0(xn, xo);
  wdrv sd(S, SE, sw); ld s0(sw, so);
  deep d0(A, jy);
  bufif1 (bw, E, EE); bid e0(bw, BE, BD);
  `define SHOW(n) always @(n) if ($time >= 500) $display("%s %b %0t", `"n`", n, $time);
  `SHOW(Y) `SHOW(po) `SHOW(qo) `SHOW(p1o) `SHOW(p2o) `SHOW(co) `SHOW(xo) `SHOW(va) `SHOW(vb) `SHOW(wo) `SHOW(jy) `SHOW(io)
  initial begin
    $sdf_annotate("tests_agent/sdf_interconnect.sdf", t);
    #1000 A = 1; P = 1; D = 3; N = 4'b1001; X = 1'bx; S = 1;
    #3 SE = 1; #1 $display("strength %v %v", sw, s0.i);      // 1004: 가는 중인 We1이 St1로 바뀐다
    #3 $display("strength %v %v", sw, s0.i);                 // 1007
    #3 SE = 0; #1 $display("strength %v %v", sw, s0.i);      // 1011: 강도만 바뀌면 바로 옮긴다
    #89 A = 0; P = 0; X = 1;
    #100 P = 1; X = 1'bz; #5 P = 0;                          // 1200~1205: 지연(10)보다 짧은 펄스
    #95 P = 1; X = 0; #10 P = 0;                             // 1300~1310: 지연과 같은 펄스는 남는다
    #190 EE = 1; E = 1; #1 $display("bid %b %b", bw, e0.seen);   // 바깥의 드라이버가 낸 값을 안에서 본다
    EE = 0; BE = 1; BD = 0; #1 $display("bid %b %b", bw, e0.seen);
    #100 $finish(0);
  end
endmodule
