// 잘못된 파일 번호, $ferror, 읽기 부족, 메모리 파일 인자
module t;
  integer fd, r, e; reg [639:0] s; reg [8:0] g; reg [15:0] m[0:3]; reg [31:0] u; reg [31:0] z; real x = 1;
  initial begin
    fd = $fopen("no/such/file", "r"); e = $ferror(fd, s); $display("%0d %0d %0s", fd, e, s);
    r = $fgetc(0); $display("%0d", r); r = $fgets(s, 32'h8000003f); e = $ferror(0, s); $display("%0d %0d %0s", r, e, s);
    fd = $fopen("/tmp/vsim_file_errors.bin", "w+b"); e = $ferror(fd, s); $display("%0d", e);
    $fwrite(fd, "%u%z", 32'h01020304, 32'b1x0z); $fwrite(fd, "a"); r = $rewind(fd);
    r = $fscanf(fd, "%u%z", u, z); $display("%0d %h %b", r, u, z); g = 9'bx; r = $fread(g, fd); $display("%0d %b", r, g);
    r = $rewind(fd); r = $fscanf(fd, "%16u", u); $display("%0d %h", r, u); r = $rewind(fd);
    r = $fread(m, fd, 2, 9); $display("%0d %h %h %h", r, m[0], m[2], m[3]); r = $fread(m, fd, 7); $display("%0d", r);
    $fclose(fd); $fdisplay(fd, "x"); $fdisplay(32'h40, "x"); $fflush(fd); $fclose(fd);
    $readmemh("/tmp/vsim_file_errors.bin", m, 1, 5); $writememh("/tmp/vsim_file_errors.bin", m, x, 9);
    $display("%0d %0d %E %G", 0.5, -2.5, 1.5e10, 1.5e30); $display("%0d %0d", $itor(10.5), $rtoi(-1.7));
  end
endmodule
