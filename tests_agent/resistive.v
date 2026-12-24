// 저항성 소자의 강도 감소 (28.13, 표 28-8). Icarus는 rnmos를 줄이지 않는다
module t;
  wire (supply0, supply1) su = 1; wire st = 1; wire (pull0, pull1) pu = 1; wire (weak0, weak1) we = 1; reg g = 1;
  rnmos a(o1, su, g), b(o2, st, g), c(o3, pu, g), d(o4, we, g), e(o5, o4, g), f(o6, o5, g); rtran r(o7, su); tran n(o8, su);
  initial begin #1 $display("%v %v %v %v %v %v %v %v", o1, o2, o3, o4, o5, o6, o7, o8); g = 1'bx; #1 $display("%v %v %v", o1, o2, o3); end
endmodule
