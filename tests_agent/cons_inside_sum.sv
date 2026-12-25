// inside의 집합에 빈 배열의 축약 메서드가 들어간 경우: 값이 1비트로 돌아와도 왼쪽의 폭으로 비교해야 한다.
// 예전에는 아래 비트만 견줘서 (v * 4) inside {0}이 v가 무엇이든 참이었다.
class C;
  rand bit [1:0] v; rand bit dy[]; rand bit signed [3:0] s; rand bit signed e[];
  constraint c { dy.size() == 0; e.size() == 0; (v * 4) inside {dy.sum()}; (s + 5'sd2) inside {e.sum(), 5'sd9}; }
endclass
module t;
  C o = new; int fails = 0;
  initial begin
    repeat (30) begin
      if (!o.randomize()) fails++;
      if (o.v != 0 || !(o.s inside {-2, 7})) begin fails++; $display("v=%0d s=%0d", o.v, o.s); end
    end
    $display("fails=%0d", fails);
  end
endmodule
