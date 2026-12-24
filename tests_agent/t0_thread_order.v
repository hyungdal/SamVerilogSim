module leaf(input a); parameter N=0; initial $display("leaf %m"); generate if (N) begin:g initial $display("leafgen %m"); end endgenerate initial $display("leaf2 %m"); endmodule
module mid; leaf #(1) l1(1'b0); initial $display("mid %m"); leaf l2(1'b1); endmodule
module t1; initial $display("t1 a"); mid m1(); genvar i; for (i=0;i<2;i=i+1) begin:lp leaf lx(1'b0); initial $display("lp %m"); end mid m2(); leaf arr[1:0](1'b0); if (1) begin: gg initial $display("gg"); end initial $display("t1 b"); always begin $display("always t1"); #10; end endmodule
module t2; initial $display("t2 a"); reg x = 1; initial $display("t2 x=%b", x); initial begin:nb reg y; y = 1; #100 $finish(0); end endmodule
