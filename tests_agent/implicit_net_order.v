// 6.10: 암시적 net은 가장 먼저 쓰인 자리에서 선언된다. 뒤에 오는 assign이나 게이트보다 앞서 포트 연결에 써도 된다
module c(input s, output r); assign r = ~s; endmodule
module t;
  wire r; c u(.s(v), .r(r)); assign v = 1'b1; and g(w, v, q); c x(.s(r), .r(q));
  initial #1 $display("%b %b %b", r, v, w);
endmodule
