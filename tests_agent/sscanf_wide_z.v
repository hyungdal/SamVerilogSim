// $sscanf의 %z에 u32 끝에 가까운 폭과 x/z가 든 자료. 폭이 자료에 맞으면 4-state 값을 그대로 읽는다.
module top;
  reg [127:0] s16;
  reg [63:0] s8;
  reg [31:0] in, a;
  reg [63:0] w;
  integer r;
  task chk(input [255:0] what, input integer got, input integer want);
    if (got !== want) $display("FAILED %0s: returned %0d, want %0d", what, got, want);
    else if (a !== 32'hdeadbeef) $display("FAILED %0s: a changed to %h", what, a);
    else $display("ok %0s: %0d", what, got);
  endtask
  initial begin
    in = 32'b000x100z_001z000x_101xxxzz_100z111x; a = 32'hdeadbeef;
    $sformat(s16, "%z%z", in, in);
    r = $sscanf(s16, "%4294967294z", a); chk("max-1", r, -1);
    r = $sscanf(s16, "%4294967295z", a); chk("max", r, -1);
    r = $sscanf(s16, "%4294967265z", a); chk("wrap edge", r, -1);
    r = $sscanf(s16, "%2147483648z", a); chk("int min", r, -1);
    r = $sscanf(s16, "%65z", a); chk("one word short", r, -1);
    $sformat(s8, "%z", in);
    r = $sscanf(s8, "%33z", a); chk("33 of 32", r, -1);
    // 폭이 자료에 딱 맞는 경우는 값이 들어온다
    w = 0; r = $sscanf(s16, "%64z", w);
    $display("fit: %0d %b", r, w);
    w = 0; r = $sscanf(s16, "%32z%4294967294z", w, a); chk("after match", r, 1);
    $display("first: %b", w[31:0]);
  end
endmodule
