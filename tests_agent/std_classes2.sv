// 내장 클래스의 상속, 여러 타입의 메시지, 기다린 순서, LRM 9.7의 예제
package p; class pkt; int id; function new(int i); id = i; endfunction endclass
class bx #(type T = int) extends mailbox #(T); int n; function new(int b = 0); super.new(b); endfunction task put(T message); super.put(message); n++; endtask endclass endpackage
module t; import p::*; typedef struct { int a; string s; } st_t; mailbox #(st_t) ms; bx #(pkt) b; std::mailbox #(pkt) mp; mailbox any; pkt k, r; st_t x, y; semaphore sm; event e; process job[3];
 task automatic consume(string n, output pkt o); mp.get(o); $display("%0t %s %0d", $time, n, o.id); endtask
 initial begin ms = new; x = '{1, "a"}; ms.put(x); x.a = 5; ms.get(y); $display("%0d %s %0d", y.a, y.s, ms.num());
  b = new(3); k = new(7); b.put(k); mp = b; mp.put(k); $display("%0d %0d", b.n, b.num()); void'(b.try_get(r)); void'(mp.try_get(r)); $display("%0d", r.id);
  fork begin pkt o; #1 consume("A", o); end begin pkt o; #2 consume("B", o); end begin #5; k = new(1); mp.put(k); k = new(2); mp.put(k); end join
  any = new; k = new(9); any.put(k); any.put(x); any.put(3.5); any.put(8'hff); begin real rr; byte bb; logic [7:0] lb; any.get(r); any.get(y); any.get(rr); $display("%0d %0d %0.1f %0d %0d", r.id, y.a, rr, any.try_get(bb), any.try_get(lb)); $display("%h", lb); end
  foreach (job[i]) fork automatic int j = i; begin job[j] = process::self(); #(j * 10 + 1); $display("%0t job %0d", $time, j); end join_none
  foreach (job[i]) wait (job[i] != null); job[1].await(); foreach (job[i]) if (job[i].status != process::FINISHED) job[i].kill(); #20; foreach (job[i]) $write("%s ", job[i].status().name()); $display;
  sm = new; fork begin sm.get(3); $display("%0t big", $time); end begin #1 sm.get(1); $display("%0t small", $time); end begin #2 sm.put(1); #1 sm.put(2); #1 sm.put(1); end join
 end endmodule
