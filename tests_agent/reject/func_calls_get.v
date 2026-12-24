// 13.4.4: 함수는 기다리는 task를 부를 수 없다
module t; semaphore s = new; function void f(); s.get(); endfunction initial f(); endmodule
