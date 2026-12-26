// $sscanf의 %u에 u32 끝에 가까운 폭: 입력이 모자라므로 -1(첫 항목) 또는 그때까지 맞춘 수를 돌려주고 대상은 그대로다.
module top;
  reg [63:0] s8;
  reg [95:0] s12;
  reg [31:0] in, a, b;
  integer r;
  task chk(input [255:0] what, input integer got, input integer want);
    if (got !== want) $display("FAILED %0s: returned %0d, want %0d", what, got, want);
    else if (a !== 32'hdeadbeef) $display("FAILED %0s: a changed to %h", what, a);
    else $display("ok %0s: %0d", what, got);
  endtask
  initial begin
    in = 32'h41424344; a = 32'hdeadbeef;
    $sformat(s8, "%u%u", in, in);
    r = $sscanf(s8, "%4294967294u", a); chk("max-1", r, -1);
    r = $sscanf(s8, "%4294967295u", a); chk("max", r, -1);
    r = $sscanf(s8, "%4294967265u", a); chk("wrap edge", r, -1);
    r = $sscanf(s8, "%4294967264u", a); chk("below wrap", r, -1);
    r = $sscanf(s8, "%2147483648u", a); chk("int min", r, -1);
    r = $sscanf(s8, "%2147483647u", a); chk("int max", r, -1);
    r = $sscanf(s8, "%65u", a); chk("one word short", r, -1);
    // 앞 항목이 맞은 뒤의 큰 폭: 맞춘 수 1을 돌려준다
    $sformat(s12, "%u%u%u", in, in, in);
    b = 0; r = $sscanf(s12, "%32u%4294967294u", b, a); chk("after match", r, 1);
    if (b !== in) $display("FAILED: b = %h", b); else $display("ok b = %h", b);
    // 빈 입력
    r = $sscanf("", "%4294967294u", a); chk("empty", r, -1);
  end
endmodule
