// 15.3, 15.4, 9.7: mailbox, semaphore, process
module t;
  mailbox #(int) m = new(2); mailbox u; semaphore s = new(1); process p; int v; string z;
  initial begin
    fork
      begin for (int i = 0; i < 5; i++) begin m.put(i); $display("%0t put %0d", $time, i); end end
      begin #5; repeat (5) begin m.get(v); $display("%0t got %0d", $time, v); #1; end end
    join
    u = new; u.put(3); u.put("abc"); u.peek(v); $display("%0d %0d", v, u.num()); $display("%0d", u.try_get(z)); u.get(v); $display("%0d", u.try_get(v)); u.get(z); $display("%s %0d %0d", z, u.num(), u.try_get(v));
    $display("%0d %0d %0d", m.try_put(1), m.try_put(2), m.try_put(3)); $display("%0d %0d", m.try_peek(v), v);
    s.get(); fork begin #3; s.put(2); end begin s.get(2); $display("%0t sem", $time); end join
    $display("%0d", s.try_get()); s.put(); $display("%0d", s.try_get());
    fork : f begin p = process::self(); forever begin #10; $display("%0t tick", $time); end end join_none
    #25 $display("%s", p.status().name()); p.suspend(); $display("%s", p.status().name()); #30 p.resume(); #11 p.kill(); $display("%s", p.status().name()); p.await(); #20;
    fork begin automatic process q = process::self(); #1 $display("a"); q.kill(); $display("no"); end begin automatic process q = process::self(); $display("%0d", q == process::self()); q.suspend(); $display("%0t resumed", $time); end begin #7; end join_any
    #3 $display("%0t end", $time);
    begin automatic process me = process::self(); string st; int a, b; st = me.get_randstate(); a = $urandom; me.set_randstate(st); b = $urandom; $display("%0d", a == b); me.srandom(5); a = $urandom; me.srandom(5); $display("%0d %s", a == $urandom, me.status().name()); end
  end
endmodule
