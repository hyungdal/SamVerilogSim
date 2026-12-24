// tranif 지연과 처음의 x, 분리된 포트를 지나가는 force
`timescale 1ns/1ps
module io(inout p, input en, input v); assign p = en ? v : 1'bz; endmodule
module t;
  reg a = 0, en = 0, v = 0; wire y, z, b1, b2; supply1 vdd; supply0 gnd;
  tranif1 #5 n0(gnd, y, a); tranif0 #5 p0(y, vdd, a); tranif1 #(3, 7) t1(vdd, z, a); tran t2(b1, b2);
  io u1(b1, en, v), u2(b2, 1'b0, 1'b0);
  initial begin
    $monitor("%0t %b %b %b %b", $time, y, z, b1, u2.p);
    #20 a = 1; #20 a = 0; #20 a = 1; #2 a = 0; #20 en = 1; #5 v = 1; #5 force b2 = 0; #5 release b2; #5 $finish(0);
  end
endmodule
