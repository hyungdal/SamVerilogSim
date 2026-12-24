// 8.25.1: 매개변수가 있는 클래스를 밖에서 이름만으로 쓸 수 없다
module t; class c #(int a = 2); parameter int b = 1; endclass initial $display("%0d", c::b); endmodule
