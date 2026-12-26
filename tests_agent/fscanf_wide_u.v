// $fscanf의 %u, %z: 파일에서 큰 폭은 파일 끝까지 읽고 -1, 32의 배수가 아닌 폭은 윗자리를 0으로 자른다.
module top;
  integer fd, r, i;
  reg [31:0] a;
  reg [63:0] w;
  reg [95:0] t;
  initial begin
    fd = $fopen("/tmp/vsim_fscanf_wide_u.bin", "wb");
    $fwrite(fd, "%u%u%u", 32'hffffffff, 32'h89abcdef, 32'h01234567);
    $fclose(fd);
    fd = $fopen("/tmp/vsim_fscanf_wide_u.bin", "rb");
    a = 32'hdeadbeef; r = $fscanf(fd, "%4294967294u", a); $display("big u: %0d %h eof=%0d", r, a, $feof(fd) != 0);
    a = 32'hdeadbeef; r = $fscanf(fd, "%u", a); $display("after eof: %0d %h", r, a);
    r = $rewind(fd);
    a = 32'hdeadbeef; r = $fscanf(fd, "%4294967295z", a); $display("big z: %0d %h", r, a);
    r = $rewind(fd);
    // 폭 1, 31, 33: 한 묶음(또는 두 묶음)을 읽고 폭 밖은 0
    a = 0; r = $fscanf(fd, "%1u", a); $display("w1: %0d %h", r, a);
    r = $rewind(fd); a = 0; r = $fscanf(fd, "%31u", a); $display("w31: %0d %h", r, a);
    r = $rewind(fd); w = 0; r = $fscanf(fd, "%33u", w); $display("w33: %0d %h", r, w);
    a = 0; r = $fscanf(fd, "%32u", a); $display("rest: %0d %h", r, a);
    r = $rewind(fd); t = 0; r = $fscanf(fd, "%96u", t); $display("w96: %0d %h", r, t);
    r = $rewind(fd); t = 96'h1; r = $fscanf(fd, "%97u", t); $display("w97: %0d %h", r, t);
    $fclose(fd);
  end
endmodule
