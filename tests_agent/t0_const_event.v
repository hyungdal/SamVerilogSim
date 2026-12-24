// 시각 0: 값 변화를 기다리는 always가 먼저 대기하고, 상수 net의 변화가 그 뒤에 이벤트를 낸다
primitive lat(q, e, d); output q; reg q; input e, d; initial q = 1'b0; table 1 1:?:1; 1 0:?:0; 0 ?:?:-; endtable endprimitive
module top;
  wire w = 1; reg r = 1; wire al = r; reg [3:0] v = 3; wire [3:0] sum = v + 1; wire [1:0] cc = {r, 1'b1}; wire nn = ~r;
  integer c_w = 0, c_al = 0, c_sum = 0, c_nn = 0, c_aw = 0, c_pos = 0;
  reg a; wire aw = a; reg [3:0] mem [0:3]; reg [1:0] ix; reg [3:0] rd; integer nmem = 0;
  wire q; reg e, d; lat u(q, e, d); reg qs;
  always @(q) qs = q;
  always @(w) c_w = c_w + 1;
  always @(al) c_al = c_al + 1;
  always @(sum) c_sum = c_sum + 1;
  always @* rd = mem[ix];
  always @(nn) c_nn = c_nn + 1;
  always @(aw) c_aw = c_aw + 1;
  always @(posedge al) c_pos = c_pos + 1;
  initial begin $display("first w=%b al=%b sum=%b cc=%b", w, al, sum, cc); a = 1; ix = 2; mem[2] = 9; #1 $display("rd=%0d qs=%b", rd, qs); a = 0; #1 $display("%0d %0d %0d %0d %0d %0d", c_w, c_al, c_sum, c_nn, c_aw, c_pos); $finish(0); end
endmodule
