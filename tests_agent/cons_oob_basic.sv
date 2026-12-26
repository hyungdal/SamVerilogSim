// 범위 밖 인덱스를 읽는 제약은 2-state 배열에서도 해가 아니다(읽은 값은 x). 동적 배열, 고정 배열, 큐, rand가 아닌 배열.
class Dyn; rand int a[]; rand int y;
  constraint sz { a.size() == 5; }
  constraint c_eq  { y == a[5]; }
  constraint c_sub { a[0] - a[5] == 3; }
  constraint c_zero { a[5] == 0; }
  constraint c_neg { y == a[-1] + 1; }
  constraint c_last { y == a[4] + 1; a[4] inside {[0:9]}; }
endclass
class Fix; rand int a[4]; rand byte b[2:5]; rand bit [3:0] d[7:4]; rand int y;
  constraint c_hi { y == a[4]; }
  constraint c_lo { y == b[1]; }
  constraint c_hi2 { b[6] == 0; }
  constraint c_dn { d[3] == 0; }
  constraint c_dn2 { y == d[8]; }
  constraint c_ok { y == a[3] + b[2] + b[5] + d[7] + d[4]; a[3] == 1; b[2] == 2; b[5] == 3; d[7] == 4; d[4] == 5; }
endclass
class Que; rand int q[$]; int s[] = '{10, 20, 30}; int sq[$] = '{7, 8}; rand int y;
  constraint sz { q.size() == 3; }
  constraint c_q { y == q[3]; }
  constraint c_s { y == s[3]; }
  constraint c_sq { y == sq[2]; }
  constraint c_sn { y == s[-1]; }
  constraint c_ok { y == s[2] + sq[1]; q[2] == 4; }
endclass
module t;
  Dyn d = new; Fix f = new; Que q = new; int n = 0, bad = 0;
  task chk(string name, int got, int want); n++; if (got !== want) begin bad++; $display("FAIL %s: randomize() returned %0d, want %0d", name, got, want); end endtask
  initial begin
    d.constraint_mode(0); d.sz.constraint_mode(1);
    chk("dyn none", d.randomize(), 1);
    d.c_eq.constraint_mode(1);   chk("dyn y == a[5]", d.randomize(), 0);          d.c_eq.constraint_mode(0);
    d.c_sub.constraint_mode(1);  chk("dyn a[0] - a[5] == 3", d.randomize(), 0);   d.c_sub.constraint_mode(0);
    d.c_zero.constraint_mode(1); chk("dyn a[5] == 0", d.randomize(), 0);          d.c_zero.constraint_mode(0);
    d.c_neg.constraint_mode(1);  chk("dyn y == a[-1] + 1", d.randomize(), 0);     d.c_neg.constraint_mode(0);
    d.c_last.constraint_mode(1); chk("dyn y == a[4] + 1", d.randomize(), 1);
    if (d.a.size() != 5 || d.y != d.a[4] + 1 || d.a[4] < 0 || d.a[4] > 9) begin bad++; $display("FAIL dyn last value"); end

    f.constraint_mode(0);
    f.c_hi.constraint_mode(1);  chk("fix y == a[4]", f.randomize(), 0);   f.c_hi.constraint_mode(0);
    f.c_lo.constraint_mode(1);  chk("fix y == b[1]", f.randomize(), 0);   f.c_lo.constraint_mode(0);
    f.c_hi2.constraint_mode(1); chk("fix b[6] == 0", f.randomize(), 0);   f.c_hi2.constraint_mode(0);
    f.c_dn.constraint_mode(1);  chk("fix d[3] == 0", f.randomize(), 0);   f.c_dn.constraint_mode(0);
    f.c_dn2.constraint_mode(1); chk("fix y == d[8]", f.randomize(), 0);   f.c_dn2.constraint_mode(0);
    f.c_ok.constraint_mode(1);  chk("fix edges in range", f.randomize(), 1);
    if (f.y != 15) begin bad++; $display("FAIL fix y=%0d", f.y); end

    q.constraint_mode(0); q.sz.constraint_mode(1);
    q.c_q.constraint_mode(1);  chk("queue y == q[3]", q.randomize(), 0);        q.c_q.constraint_mode(0);
    q.c_s.constraint_mode(1);  chk("state y == s[3]", q.randomize(), 0);        q.c_s.constraint_mode(0);
    q.c_sq.constraint_mode(1); chk("state queue y == sq[2]", q.randomize(), 0); q.c_sq.constraint_mode(0);
    q.c_sn.constraint_mode(1); chk("state y == s[-1]", q.randomize(), 0);       q.c_sn.constraint_mode(0);
    q.c_ok.constraint_mode(1); chk("state in range", q.randomize(), 1);
    if (q.y != 38 || q.q[2] != 4) begin bad++; $display("FAIL queue y=%0d", q.y); end
    $display("%0d checks, %0d bad", n, bad);
    if (!bad) $display("PASS");
  end
endmodule
