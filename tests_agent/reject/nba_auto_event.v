// args: -g2012
// NBA 이벤트 제어에 자동 변수를 쓸 수 없다
module t; reg g; task automatic k; reg l; g <= @(l) 0; endtask endmodule
