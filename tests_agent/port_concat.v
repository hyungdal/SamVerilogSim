// 23.2.2.1: 이어 붙인 포트는 구성원마다 방향에 맞게 연결된다. 21.3.1: $fclose는 그 파일의 $fmonitor를 취소한다
module m(.p({a, b}), .q({c, d}));
  input [1:0] a; output [1:0] b; input c, d;
  assign b = ~a; assign d = 1'b1;
endmodule
module d1(.p({i, o})); input i; output o; assign o = i === 1'bz; endmodule
module u #(parameter W = 4) (input [W-1:0] i, output [W-1:0] o); assign o = i; endmodule
module t;
  reg [1:0] v; wire [1:0] a = v, b, e; wire [1:0] q; integer f; reg r;
  m x(.p({a, b}), .q(q));
  d1 y[1:0](.p());
  initial begin
    r = 0; v = 1; #1 $display("%b %b %b", b, x.a, q); v = 2; #1 $display("%b", b);
    $display("%b%b", y[0].o, y[1].o);
    f = $fopen("/dev/null", "w"); $fmonitor(f, "BAD %b", r); #1 $fclose(f);
    f = $fopen("/dev/stdout", "a"); r = 1; #1 $fclose(f); $display("end");
  end
endmodule
