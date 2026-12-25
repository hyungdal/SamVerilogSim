// args: -gspecify
// 두 신호 체크의 경계(31.3, 31.4.4, 31.4.5), 조건(31.7), 에지 목록(31.5), 벡터(31.8), notifier(31.6)
`timescale 1ns/1ps
module pairs(input r, d);
  reg [7:0] f = 0; reg n0 = 0, n1 = 0, n2 = 0, n3 = 0, n4 = 0, n5 = 0, n6 = 0, n7 = 0;
  specify
    $setup(d, posedge r, 10, n0);
    $hold(posedge r, d, 10, n1);
    $setuphold(posedge r, d, 10, 5, n2);
    $removal(posedge r, d, 10, n3);
    $recovery(posedge r, d, 10, n4);
    $recrem(posedge r, d, 10, 5, n5);
    $setuphold(posedge r, d, 0, 5, n6);
    $setuphold(posedge r, d, 5, 0, n7);
  endspecify
  always @(n0) f[0] = 1; always @(n1) f[1] = 1; always @(n2) f[2] = 1; always @(n3) f[3] = 1;
  always @(n4) f[4] = 1; always @(n5) f[5] = 1; always @(n6) f[6] = 1; always @(n7) f[7] = 1;
endmodule
module conds(input r, d, en, input [1:0] v);
  reg [7:0] f = 0; reg n0 = 0, n1 = 0, n2 = 0, n3 = 0, n4 = 0, n5 = 0, n6 = 0, n7 = 0;
  specify
    $hold(posedge r, d &&& en, 10, n0);
    $hold(posedge r, d &&& ~en, 10, n1);
    $hold(posedge r, d &&& (en === 1'b1), 10, n2);
    $hold(posedge r, d &&& (en !== 1'b1), 10, n3);
    $hold(posedge r, d &&& (en == 1'b1), 10, n4);
    $hold(posedge r, d &&& (en != 1'b1), 10, n5);
    $hold(posedge r &&& v, d, 10, n6);
    $hold(posedge r &&& v[1], d, 10, n7);
  endspecify
  always @(n0) f[0] = 1; always @(n1) f[1] = 1; always @(n2) f[2] = 1; always @(n3) f[3] = 1;
  always @(n4) f[4] = 1; always @(n5) f[5] = 1; always @(n6) f[6] = 1; always @(n7) f[7] = 1;
endmodule
module edges(input r, d);
  reg [3:0] f = 0; reg n0 = 0, n1 = 0, n2 = 0, n3 = 0;
  specify
    $hold(posedge r, d, 10, n0);
    $hold(negedge r, d, 10, n1);
    $hold(edge [01, x0] r, d, 10, n2);
    $hold(edge r, d, 10, n3);
  endspecify
  always @(n0) f[0] = 1; always @(n1) f[1] = 1; always @(n2) f[2] = 1; always @(n3) f[3] = 1;
endmodule
module one(input r);
  reg nw = 0, np = 0;
  specify $width(posedge r, 10, 3, nw); $period(negedge r, 20, np); endspecify
  always @(nw) $display("  width violation at %0t", $time);
  always @(np) $display("  period violation at %0t", $time);
endmodule
module vec(input r, input [3:0] d);
  integer c = 0; reg n = 0;
  specify $setuphold(posedge r, d, 4, 4, n); endspecify
  always @(n) c = c + 1;
endmodule
module gates(input r, d, st, ck);
  reg n = 0; integer c = 0;
  specify $setuphold(posedge r, posedge d, 5, 5, n, st, ck); endspecify
  always @(n) c = c + 1;
endmodule
primitive udff(q, c, d, n); output q; reg q; input c, d, n;
  table
    r 0 ? : ? : 0; r 1 ? : ? : 1; n ? ? : ? : -; ? * ? : ? : -; ? ? * : ? : x;
  endtable
endprimitive
module ff(input c, d, output q);
  reg n;
  udff u(q, c, d, n);
  specify $setup(d, posedge c, 2, n); endspecify
endmodule
module tb;
  reg r = 0, d = 0, en = 1; reg [1:0] v = 0; reg er = 0, ed = 0, wr = 0, vr = 0, gr = 0, gd = 0, st = 1, ck = 1, fc = 0, fd = 0; reg [3:0] vd = 0; wire fq; integer i;
  pairs p(r, d); conds c(r, d, en, v); edges e(er, ed); one o(wr); vec w(vr, vd); gates g(gr, gd, st, ck); ff f(fc, fd, fq);
  task run(input integer x, input ref1);   // 데이터를 기준보다 x 뒤에 바꾼다. x가 0이면 ref1이 먼저 바뀔 쪽을 정한다
    begin
      p.f = 0; c.f = 0; #100;
      if (x < 0) begin d = ~d; #(-x) r = 1; end
      else if (x > 0) begin r = 1; #x d = ~d; end
      else if (ref1) begin r = 1; #0 d = ~d; end
      else begin d = ~d; #0 r = 1; end
      #100 r = 0;
    end
  endtask
  task edg(input a, b); begin er = a; #100 e.f = 0; er = b; #1 ed = ~ed; #100 $display("edge %b%b: %b", a, b, e.f); end endtask
  task pulse(input integer hi, lo); begin wr = 1; #hi wr = 0; #lo; end endtask
  initial begin
    run(-10, 0); $display("x=-10 %b", p.f); run(-9, 0); $display("x=-9 %b", p.f); run(-5, 0); $display("x=-5 %b", p.f); run(-4, 0); $display("x=-4 %b", p.f);
    run(0, 0); $display("x=0 data first %b", p.f); run(0, 1); $display("x=0 reference first %b", p.f);
    run(1, 0); $display("x=1 %b", p.f); run(4, 0); $display("x=4 %b", p.f); run(5, 0); $display("x=5 %b", p.f); run(9, 0); $display("x=9 %b", p.f); run(10, 0); $display("x=10 %b", p.f);
    en = 0; run(1, 0); $display("en=0 %b", c.f[5:0]); en = 1; run(1, 0); $display("en=1 %b", c.f[5:0]); en = 1'bx; run(1, 0); $display("en=x %b", c.f[5:0]); en = 1'bz; run(1, 0); $display("en=z %b", c.f[5:0]);
    v = 2'b10; run(1, 0); $display("v=10 %b", c.f[7:6]); v = 2'b01; run(1, 0); $display("v=01 %b", c.f[7:6]);
    edg(0, 1); edg(1, 0); edg(0, 1'bx); edg(1'bx, 1); edg(1, 1'bz); edg(1'bz, 0);
    $display("pulses from %0t", $time);
    pulse(3, 50); pulse(4, 50); pulse(9, 50); pulse(10, 50); pulse(12, 7); pulse(12, 8); pulse(12, 50);
    #100 vd = 4'b1111; #1 vr = 1; #1 vd = 4'b0000; #1 vd = 4'b0001; #20 $display("vector violations %0d", w.c);   // 여러 비트가 함께 바뀌면 한 번
    // 시각 기록 조건이 거짓이면 기록하지 않고, 판정 조건이 거짓이면 기록만 한다
    #100 st = 0; gr = 1; #1 st = 1; gd = 1; #50 gr = 0; gd = 0; $display("stamp off %0d", g.c);
    #100 ck = 0; gd = 1; #1 ck = 1; gr = 1; #50 gr = 0; gd = 0; $display("check off %0d", g.c);
    #100 gr = 1; #1 ck = 0; gd = 1; #50 $display("check off at data %0d", g.c);
    #100 fd = 1; #2 fc = 1; #5 $display("ff %b", fq); fc = 0; #5 fd = 0; #1 fc = 1; #5 $display("ff %b", fq); fc = 0; #5 fc = 1; #5 $display("ff %b", fq);
    #1 f.n = 1'bz; fc = 0; #5 fd = 1; #1 fc = 1; #5 $display("notifier %b", f.n);
  end
endmodule
