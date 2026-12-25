// rand_mode()와 constraint_mode() (IEEE 1800-2017 18.8, 18.9), randomize(null)과 randomize(변수 목록) (18.11).
// 제약 c1~c3은 풀린다. 꺼 둔 변수는 상태 변수라 그 값이 제약에 맞아야 한다(x는 7로 둔다).
typedef enum { RED, GREEN, BLUE } color_t;
typedef struct { rand bit [3:0] a; int keep; randc bit [1:0] c; } st_t;
class Sub;
  rand bit [15:0] v;
  int n;
endclass
class C;
  rand bit [15:0] x;
  rand bit [15:0] y;
  bit [15:0] z;
  randc bit [2:0] cyc;
  randc color_t ccol;
  rand bit [15:0] arr[4];
  rand st_t st;
  rand Sub sub;
  rand bit [15:0] aa[int];
  static rand bit [15:0] sr;
  constraint c1 { x < 10; }
  constraint c2 { y > 3; }
  static constraint c3 { x != y; }
  function new(); sub = new; aa[5] = 0; aa[9] = 0; endfunction
  function void off_inside(); y.rand_mode(0); rand_mode(1); x.rand_mode(0); c1.constraint_mode(0); endfunction
  function int self_rand(); return randomize(); endfunction
endclass
module top;
  C c, d; int i, n; bit [7:0] seen; bit dup; bit [15:0] ox, oy, oz; bit [15:0] oarr[4]; string s; bit [15:0] v1[5], v2[5];
  function automatic bit same4(bit [15:0] a[4], bit [15:0] b[4]); return a == b; endfunction
  initial begin
    c = new;
    // randc: 한 순환 8번에 8개 값
    repeat (3) begin seen = 0; dup = 0; for (i = 0; i < 8; i++) begin void'(c.randomize()); if (seen[c.cyc]) dup = 1; seen[c.cyc] = 1; end $display("randc %b %b", seen, dup); end
    begin bit [2:0] s3; repeat (2) begin s3 = 0; dup = 0; for (i = 0; i < 3; i++) begin void'(c.randomize()); if (s3[c.ccol]) dup = 1; s3[c.ccol] = 1; end $display("randc enum %b %b", s3, dup); end end
    // rand_mode: 변수
    c.x = 16'h0007; c.x.rand_mode(0); n = 0; repeat (10) begin void'(c.randomize()); if (c.x != 16'h0007) n++; end
    $display("x off: changed %0d mode x=%0d y=%0d", n, c.x.rand_mode(), c.y.rand_mode());
    c.x.rand_mode(1); n = 0; repeat (10) begin void'(c.randomize()); if (c.x != 16'h0007) n++; end $display("x on: changed %b", n > 5);
    // 객체 전체
    c.rand_mode(0); ox = c.x; oy = c.y; oarr = c.arr; n = 0; repeat (10) begin void'(c.randomize()); if (c.x != ox || c.y != oy || !same4(c.arr, oarr)) n++; end
    $display("all off: changed %0d modes %0d %0d %0d", n, c.x.rand_mode(), c.arr[1].rand_mode(), c.sub.rand_mode());
    c.rand_mode(1);
    // 원소
    c.arr[2].rand_mode(0); c.arr[2] = 16'hbeef; n = 0; repeat (10) begin oarr = c.arr; void'(c.randomize()); if (c.arr[2] != 16'hbeef) n++; end
    $display("arr[2] off: changed %0d, others %b, modes %0d %0d", n, c.arr[0] != oarr[0] || c.arr[1] != oarr[1], c.arr[2].rand_mode(), c.arr[3].rand_mode());
    c.arr.rand_mode(0); c.arr[1].rand_mode(1); oarr = c.arr; n = 0; repeat (10) void'(c.randomize());
    $display("only arr[1] on: %b %b %b %b", c.arr[0] == oarr[0], c.arr[1] != oarr[1], c.arr[2] == oarr[2], c.arr[3] == oarr[3]);
    c.arr.rand_mode(1); $display("arr on again: %0d %0d", c.arr[0].rand_mode(), c.arr[2].rand_mode());
    // 구조체 멤버
    c.st.keep = 42; c.st.a.rand_mode(0); c.st.a = 4'h9; repeat (10) void'(c.randomize()); $display("st.a off: %h keep %0d mode %0d %0d", c.st.a, c.st.keep, c.st.a.rand_mode(), c.st.c.rand_mode());
    c.st.rand_mode(1); $display("st on: %0d", c.st.a.rand_mode());
    // 연관 배열 원소
    c.aa[9].rand_mode(0); c.aa[9] = 16'h7777; repeat (10) void'(c.randomize()); $display("aa[9] off: %h modes %0d %0d", c.aa[9], c.aa[5].rand_mode(), c.aa[9].rand_mode());
    // 객체 핸들: 변수의 상태만 바뀐다
    c.sub.rand_mode(0); c.sub.v = 16'h1111; repeat (10) void'(c.randomize()); $display("sub off: %h mode %0d inner %0d", c.sub.v, c.sub.rand_mode(), c.sub.v.rand_mode());
    c.sub.rand_mode(1); n = 0; repeat (10) begin void'(c.randomize()); if (c.sub.v != 16'h1111) n++; end $display("sub on: %b", n > 5);
    c.sub.v.rand_mode(0); c.sub.v = 16'h2222; repeat (10) void'(c.randomize()); $display("sub.v off: %h", c.sub.v); c.sub.v.rand_mode(1);
    // 정적 변수의 상태는 모든 객체가 같이 쓴다
    d = new; d.sr.rand_mode(0); C::sr = 16'h5555; repeat (5) begin void'(c.randomize()); void'(d.randomize()); end $display("static off: %h %0d %0d", C::sr, c.sr.rand_mode(), d.sr.rand_mode());
    d.rand_mode(1); n = 0; repeat (10) begin void'(c.randomize()); if (C::sr != 16'h5555) n++; end $display("static on: %b %0d", n > 5, c.sr.rand_mode());
    // 클래스 안에서 이름만
    c.off_inside(); $display("inside: x=%0d y=%0d c1=%0d c2=%0d", c.x.rand_mode(), c.y.rand_mode(), c.c1.constraint_mode(), c.c2.constraint_mode());
    c.rand_mode(1);
    // constraint_mode
    c.constraint_mode(0); $display("cm all off: %0d %0d %0d", c.c1.constraint_mode(), c.c2.constraint_mode(), c.c3.constraint_mode());
    $display("cm static shared: %0d other obj c1=%0d", d.c3.constraint_mode(), d.c1.constraint_mode());
    c.c2.constraint_mode(1); c.c3.constraint_mode(1); $display("cm: %0d %0d %0d %0d", c.c1.constraint_mode(), c.c2.constraint_mode(), c.c3.constraint_mode(), d.c3.constraint_mode());
    // randomize(null), 인자 목록
    ox = c.x; oy = c.y; i = c.randomize(null); $display("null: %0d %b", i, ox == c.x && oy == c.y);
    c.z = 0; n = 0; repeat (10) begin ox = c.x; void'(c.randomize(z)); if (c.x != ox) n++; end $display("list z: x changed %0d z set %b", n, c.z != 0);
    n = 0; ox = c.x; oz = c.z; repeat (10) begin void'(c.randomize(y)); if (c.x != ox || c.z != oz) n++; end $display("list y: others changed %0d", n);
    $display("self %0d", c.self_rand());
  end
endmodule
