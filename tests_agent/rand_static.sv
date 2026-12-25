// 정적 rand 변수와 객체 핸들의 큐 (IEEE 1800-2017 18.4, 18.5.9, 18.8): 정적 변수의 rand_mode와 randc 순환은 모든 객체가 같이 쓴다.
typedef struct { rand bit [7:0] a; bit [7:0] b; } s_t;
class C;
  static rand bit [15:0] sarr[4];
  static rand s_t ss;
  static randc bit [1:0] src;
  rand bit [15:0] qq[$];
  rand C kids[$];
  rand bit [15:0] v;
  int depth;
endclass
module top;
  C c, d; int n, i; bit [3:0] seen; bit dup;
  always @(C::sarr[1]) n++;
  initial begin
    c = new; d = new; C::ss.b = 8'h33;
    repeat (6) begin void'(c.randomize()); #1; end
    $display("static elem events %b, ss.a set %b, ss.b %h", n >= 5, C::ss.a != 0, C::ss.b);
    c.sarr[2].rand_mode(0); C::sarr[2] = 16'hcafe; repeat (4) void'(d.randomize()); $display("static elem off: %h %0d %0d", C::sarr[2], d.sarr[2].rand_mode(), d.sarr[1].rand_mode());
    c.ss.a.rand_mode(0); C::ss.a = 8'h11; repeat (4) void'(d.randomize()); $display("static member off: %h", C::ss.a);
    // 정적 randc의 순환은 객체가 같이 쓴다
    repeat (2) void'(c.randomize());
    seen = 0; dup = 0; for (i = 0; i < 4; i++) begin void'((i & 1 ? c : d).randomize()); if (seen[C::src]) dup = 1; seen[C::src] = 1; end $display("static randc %b %b", seen, dup);
    // 큐에 든 객체들
    repeat (3) begin C k; k = new; c.kids.push_back(k); end c.kids.push_back(null); c.kids.push_back(c);
    c.qq = '{0, 0, 0}; void'(c.randomize()); $display("queue of handles: %b %b %b size %0d", c.kids[0].v != 0, c.kids[2].v != 0, c.qq[2] != 0 || c.qq[0] != 0, c.kids.size());
    c.kids[1].v = 16'h4242; c.kids[1].rand_mode(0); void'(c.randomize()); $display("queue elem handle off: %h, obj mode %0d", c.kids[1].v, c.kids[1].v.rand_mode());
  end
endmodule
