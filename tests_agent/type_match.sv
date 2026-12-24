// 형 비교(6.23, 6.22.1), 배열 slice 대입(7.4.3, 7.6), $ungetc(21.3.4.1), 코드 커버리지 함수(40.3.2), interface class의 이름 충돌 해소(8.26.6)
module sub #(type T = int) (); initial #1 case (type(T)) type(int), type(byte): $display("%m int or byte"); type(logic [11:0]): $display("%m l12"); type(real): $display("%m real"); default: $display("%m other"); endcase endmodule
module top;
  typedef struct { int a; } s_t; typedef s_t s2_t; typedef struct { int a; } s3_t; typedef enum { A, B } e_t; typedef e_t e2_t; typedef enum { C, D } e3_t; typedef int d_t[7:0]; typedef int u_t[0:7]; typedef byte my_byte; typedef bit signed [7:0] my_char;
  sub u0 (); sub #(byte) u1 (); sub #(logic [11:0]) u2 (); sub #(real) u3 (); sub #(logic [0:11]) u4 (); sub #(string) u5 ();
  interface class i1 #(type T = logic); typedef T t1; pure virtual function int f(T a); endclass
  interface class i2 #(type T = logic); pure virtual function int f(T a); pure virtual function int g(); endclass
  interface class i3 extends i1 #(int), i2 #(int); typedef int T; endclass
  class impl implements i3; virtual function int f(int a); return a + 1; endfunction virtual function int g(); return 7; endfunction endclass
  class par #(int a = 25); parameter int b = a + 1; static function int self(); return par::b; endfunction endclass
  int a[7:0], b[0:7], q[$], c[3:0]; int fd, ch; i3 h; impl o;
  initial begin
    $display("%b%b%b%b", type(s_t) == type(s2_t), type(s_t) == type(s3_t), type(e_t) === type(e2_t), type(e_t) === type(e3_t));
    $display("%b%b%b%b", type(my_byte) == type(my_char), type(logic [7:0]) == type(logic [0:7]), type(int) != type(integer), type(int) !== type(int unsigned));
    $display("%b%b%b", type(u_t) == type(d_t), type(a) == type(d_t), type(a[0] + 1) == type(int));
    foreach (a[i]) a[i] = i; b = a; $display("%p", b);
    a[5:3] = a[2:0]; $display("%p", a);
    b[2:4] = a[7:5]; $display("%p", b);
    c = '{40, 30, 20, 10}; a[3:0] <= c; #0 $display("%0d", a[3]); #1 $display("%p", a[3:0]);
    q = '{1, 2, 3}; a[2:0] = q; $display("%p", a[2:0]); {>>{b[0:1]}} = 64'h5_0000_0006; $display("%0d %0d", b[0], b[1]);
    a[1+:3] = b[0+:3]; $display("%p", a);
    fd = $fopen("/dev/null", "r"); $display("%0d", $ungetc("x", fd)); ch = $fgetc(fd); $display("%c %0d", ch, $fgetc(fd)); $fclose(fd);
    $display("%0d %0d", $coverage_control(`SV_COV_CHECK, `SV_COV_TOGGLE, `SV_COV_HIER, "top"), $coverage_get_max(`SV_COV_TOGGLE, `SV_COV_HIER, top));
    o = new; h = o; $display("%0d %0d", h.f(4), h.g()); $display("%0d %0d %0d", par#()::b, par#(3)::b, par#(4)::self());
  end
endmodule
