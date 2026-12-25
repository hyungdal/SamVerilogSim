// randomize()의 뼈대 (IEEE 1800-2017 18.4, 18.6): rand/randc 변수의 형, pre/post_randomize, 객체 멤버.
// 난수 값은 실행마다 달라도 되므로 성질만 본다(값이 정해졌는지, 범위, 바뀌지 않아야 할 것).
typedef enum { RED = 3, GREEN = 10, BLUE = 200 } color_t;
typedef struct { rand bit [3:0] a; int keep; randc bit [1:0] c; rand byte arr[2]; } st_t;
typedef struct packed { bit [3:0] hi; bit [3:0] lo; } pk_t;
class Sub;
  rand bit [15:0] v;
  int pre_n, post_n;
  function void pre_randomize(); pre_n++; endfunction
  function void post_randomize(); post_n++; endfunction
endclass
class Base;
  rand int x;
  rand logic [3:0] nib;
  int plain = 5;
  string log;
  function void pre_randomize(); log = {log, "Bpre "}; endfunction
  function void post_randomize(); log = {log, "Bpost "}; endfunction
endclass
class C extends Base;
  rand color_t col;
  randc bit [2:0] cyc;
  randc color_t ccol;
  randc int wide_c;
  rand bit [99:0] wide;
  rand pk_t pk;
  rand bit [15:0] arr[4];
  rand bit [7:0] md[2][3];
  rand int dyn[];
  rand int q[$];
  rand bit [15:0] aa[string];
  rand st_t st;
  rand Sub sub;
  rand Sub subs[2];
  rand Sub none;
  Sub notrand;
  static rand bit [15:0] sr;
  function new(); sub = new; notrand = new; subs[0] = new; subs[1] = sub; dyn = new[3]; q = '{0, 0}; aa["k"] = 0; aa["m"] = 0; st.keep = 77; endfunction
  function void pre_randomize(); super.pre_randomize(); log = {log, "Cpre "}; endfunction
  function void post_randomize(); log = {log, "Cpost "}; super.post_randomize(); endfunction
endclass
class NoHooks extends Base;   // 재정의하지 않으면 기반 클래스의 것이 불린다
  rand byte b;
endclass
class Plain;                  // pre/post_randomize가 없는 클래스에서도 부를 수 있다 (18.6.2)
  rand byte b;
  int n;
  function void go(); pre_randomize(); this.post_randomize(); n++; endfunction
endclass
module top;
  C c; NoHooks nh; Plain pl; Sub keep_sub; int ok, i, n; bit [7:0] seen; bit [3:0] s4; bit dup, bad; int hist[int];
  bit [15:0] oarr[4]; bit [99:0] ow; int woke;
  initial begin
    c = new; keep_sub = c.sub;
    ok = c.randomize();
    $display("ok=%0d log=%s", ok, c.log);
    $display("state kept: plain=%0d keep=%0d", c.plain, c.st.keep);
    $display("sizes: %0d %0d %0d", c.dyn.size(), c.q.size(), c.aa.size());
    $display("handles kept: %b %b %b", c.sub == keep_sub, c.none == null, c.subs[1] == keep_sub);
    $display("sub hooks: pre=%0d post=%0d, subs[0] pre=%0d, notrand pre=%0d", c.sub.pre_n, c.sub.post_n, c.subs[0].pre_n, c.notrand.pre_n);
    // 4-state 변수에도 x나 z가 들어가지 않는다
    bad = 0; repeat (20) begin void'(c.randomize()); if (^c.nib === 1'bx || ^c.x === 1'bx) bad = 1; if (!(c.col inside {RED, GREEN, BLUE})) bad = 1; end
    $display("known and enum in range: %b", !bad);
    // 여러 번 돌리면 모든 rand 변수가 바뀐다
    n = 0; repeat (8) begin oarr = c.arr; ow = c.wide; void'(c.randomize()); if (c.arr[0] != oarr[0] && c.arr[3] != oarr[3] && c.wide != ow && c.wide[99:64] != ow[99:64]) n++; end
    $display("arrays and wide change: %b", n >= 6);
    n = 0; repeat (8) begin void'(c.randomize()); if (c.dyn[2] != 0 && c.q[1] != 0 && c.aa["k"] != 0 && c.aa["m"] != 0 && C::sr != 0 && c.sub.v != 0 && c.subs[0].v != 0) n++; end
    $display("dynamic, queue, assoc, static, sub-objects set: %b", n >= 6);
    n = 0; repeat (8) begin void'(c.randomize()); if (c.md[0][0] != 0 || c.md[1][2] != 0) n++; if (c.pk.hi != 0 || c.pk.lo != 0) n++; if (c.st.arr[0] != 0 || c.st.arr[1] != 0) n++; end
    $display("multi-dim, packed struct, struct array member set: %b, keep=%0d", n >= 18, c.st.keep);
    // randc: 한 순환 안에서는 같은 값이 다시 나오지 않는다 (18.4.2)
    c = new;
    repeat (3) begin seen = 0; dup = 0; for (i = 0; i < 8; i++) begin void'(c.randomize()); if (seen[c.cyc]) dup = 1; seen[c.cyc] = 1; end $write("randc %b %b; ", seen, dup); end $display("");
    c = new;
    repeat (2) begin n = 0; dup = 0; for (i = 0; i < 3; i++) begin void'(c.randomize()); if (hist.exists(c.ccol)) dup = 1; hist[c.ccol] = 1; end $write("randc enum %0d %b; ", hist.size(), dup); hist.delete(); end $display("");
    c = new; dup = 0; repeat (200) begin void'(c.randomize()); if (hist.exists(c.wide_c)) dup = 1; hist[c.wide_c] = 1; end $display("randc int: %0d distinct, dup %b", hist.size(), dup);
    c = new; dup = 0; s4 = 0; for (i = 0; i < 4; i++) begin void'(c.randomize()); if (s4[c.st.c]) dup = 1; s4[c.st.c] = 1; end $display("randc struct member: %b %b", s4, dup);
    // 기반 클래스의 pre/post_randomize
    nh = new; void'(nh.randomize()); $display("inherited hooks: %s", nh.log);
    pl = new; pl.go(); void'(pl.randomize()); $display("built-in hooks: %0d", pl.n);
    // 속성을 기다리는 프로세스가 깨어난다
    fork begin @(c.x); woke = 1; end join_none
    #1 void'(c.randomize()); #1 $display("woke %0d", woke);
  end
endmodule
