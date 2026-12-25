// 객체의 난수 상태 (IEEE 1800-2017 18.13.3~18.13.5, 18.14.3): srandom, get/set_randstate, 객체 안정성, 얕은 복사.
// 객체 멤버의 고리와 null 핸들 (18.5.9), std::randomize (18.12).
class Node;
  rand bit [31:0] v;
  rand Node next;
  int pre_n, post_n;
  function void pre_randomize(); pre_n++; endfunction
  function void post_randomize(); post_n++; endfunction
endclass
class P;
  rand bit [31:0] a, b;
  randc bit [3:0] rc;
  function new(int seed = -1); if (seed >= 0) this.srandom(seed); endfunction
endclass
class Maker;
  rand Node n;
  function void pre_randomize(); if (n == null) n = new; endfunction
endclass
typedef struct { rand bit [7:0] r; bit [7:0] k; } s_t;
module top;
  P p, q, r; Node n1, n2; Maker m; string st; bit [31:0] a1[4], a2[4]; int i, ok;
  bit [31:0] mv; logic [7:0] lv; int arr[3]; bit [3:0] nib; s_t sv; int dq[$];
  function automatic int scope_fn(); int x, y; int cnt; cnt = 0; repeat (20) begin ok = std::randomize(x, y); if (x != y) cnt++; end return cnt; endfunction
  always @(mv) $display("mv changed");
  initial begin
    // 같은 시드면 같은 수열
    p = new(7); q = new(7); r = new(8);
    for (i = 0; i < 4; i++) begin void'(p.randomize()); void'(q.randomize()); void'(r.randomize()); a1[i] = p.a; a2[i] = r.a; if (p.a != q.a || p.b != q.b || p.rc != q.rc) $display("FAIL same seed"); end
    $display("seed: same ok, other differs %b", a1 != a2);
    // get/set_randstate
    st = p.get_randstate(); void'(p.randomize()); a1[0] = p.a; a1[1] = p.b; void'(p.randomize());
    p.set_randstate(st); void'(p.randomize()); $display("randstate: %b len %0d", a1[0] == p.a && a1[1] == p.b, st.len());
    // 얕은 복사는 난수 상태도 복사한다 (8.12)
    p.a.rand_mode(0); q = new p; void'(p.randomize()); void'(q.randomize()); $display("copy: %b mode %0d", p.b == q.b, q.a.rand_mode());
    // 객체 안정성: 다른 객체를 randomize해도 수열이 바뀌지 않는다
    p = new(3); void'(p.randomize()); void'(p.randomize()); a1[0] = p.a;
    p = new(3); void'(p.randomize()); void'(r.randomize()); r = new; void'($urandom); void'(p.randomize()); $display("stability: %b", a1[0] == p.a);
    // 스레드 시드가 같으면 새 객체의 수열도 같다
    process::self().srandom(11); p = new; void'(p.randomize()); a1[0] = p.a;
    process::self().srandom(11); p = new; void'(p.randomize()); $display("thread seed: %b", a1[0] == p.a);
    // 객체 고리, null 핸들
    n1 = new; n2 = new; n1.next = n2; n2.next = n1; ok = n1.randomize(); $display("cycle: %0d pre %0d %0d post %0d %0d", ok, n1.pre_n, n2.pre_n, n1.post_n, n2.post_n);
    n2.next = null; ok = n1.randomize(); $display("null: %0d pre %0d %0d", ok, n1.pre_n, n2.pre_n);
    n1.next.rand_mode(0); ok = n1.randomize(); $display("handle off: pre %0d %0d", n1.pre_n, n2.pre_n);
    m = new; ok = m.randomize(); $display("made in pre: %b pre %0d", m.n != null, m.n.pre_n);
    // std::randomize
    $display("scope: %b", scope_fn() > 15);
    mv = 0; #1 ok = std::randomize(mv); #1 $display("mv set %b ok %0d", mv != 0, ok);
    lv = 'x; arr = '{0, 0, 0}; nib = 0; sv.r = 0; sv.k = 8'h5a; dq = '{0, 0};
    repeat (4) ok = randomize(lv, arr, sv, dq) ; $display("lv known %b arr %b k %h dq %0d %b", ^lv !== 1'bx, arr[0] != 0 || arr[1] != 0 || arr[2] != 0, sv.k, dq.size(), dq[0] != 0 || dq[1] != 0);
    ok = std::randomize(arr[1], lv[3:0]); ok = std::randomize(); $display("no args %0d", ok);
    ok = std::randomize(nib) with { nib > 3; };
  end
endmodule
