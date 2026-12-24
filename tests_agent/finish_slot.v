module top; reg a, b; wire w = a; 
 initial begin $monitor("mon a=%b", a); $strobe("st a=%b", a); a = 0; #10 a = 1; $strobe("strobe a=%b", a); $finish; $display("after finish"); end
 initial begin #10 $display("other thread"); b <= 1; #0 $display("other after #0"); end
 always @(b) $display("b=%b", b); always @(w) $display("w=%b", w);
endmodule
