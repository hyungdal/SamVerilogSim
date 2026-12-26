// 호출 사이에 상태가 바뀌는 경우: 인덱스가 범위 안팎을 오가고, 배열의 크기가 바뀌어 같은 인덱스가 범위 안이 되거나 밖이 된다.
// 실패한 호출은 값을 바꾸지 않고(18.6.3), 다음 호출에 영향을 남기지 않는다. 풀이기가 읽기만으로 큐를 늘리지도 않는다.
class C; rand int a[]; rand int y; int s[]; int q[$]; int k; rand int r[$];
  constraint keep { a.size() == a.size(); }
  constraint c_s { y == s[k] + 1; }
  constraint c_q { y == q[k] * 2; }
  constraint c_a { a[k] == 77; y == a[k]; }
  constraint c_r { y == r[k]; }
endclass
module t;
  C c = new; int n = 0, bad = 0;
  task chk(string name, bit ok); n++; if (!ok) begin bad++; $display("FAIL %s", name); end endtask
  initial begin
    c.constraint_mode(0); c.a = new[3]; c.s = '{1, 2, 3}; c.q = '{4, 5};
    // 상태 인덱스가 오간다
    c.c_s.constraint_mode(1);
    c.k = 2; chk("k=2", c.randomize() && c.y == 4);
    c.k = 3; chk("k=3 fails", !c.randomize()); chk("failure keeps y", c.y == 4);
    c.k = 0; chk("k=0", c.randomize() && c.y == 2);
    c.k = -1; chk("k=-1 fails", !c.randomize() && c.y == 2);
    // 배열이 커지면 같은 인덱스가 범위 안이 된다
    c.k = 3; chk("k=3 fails again", !c.randomize());
    c.s = new[4](c.s); c.s[3] = 40; chk("grown array", c.randomize() && c.y == 41);
    c.s = new[2](c.s); chk("shrunk array", !c.randomize() && c.y == 41);
    c.s.delete(); c.k = 0; chk("empty array", !c.randomize() && c.y == 41);
    c.c_s.constraint_mode(0);
    // 상태 큐: push와 pop
    c.c_q.constraint_mode(1); c.k = 2;
    chk("queue k=2 fails", !c.randomize()); chk("the queue was only read", c.q.size() == 2);
    c.q.push_back(6); chk("after push_back", c.randomize() && c.y == 12);
    void'(c.q.pop_front()); chk("after pop_front", !c.randomize() && c.y == 12 && c.q.size() == 2);
    c.k = 1; chk("queue k=1", c.randomize() && c.y == 12 && c.q[1] == 6);
    c.c_q.constraint_mode(0);
    // rand 동적 배열: 크기를 바꾸지 않는 제약에서 원소 인덱스
    c.c_a.constraint_mode(1); c.k = 3;
    chk("rand array k=3 fails", !c.randomize() && c.a.size() == 3);
    c.a = new[4]; chk("rand array grown", c.randomize() && c.a[3] == 77 && c.y == 77 && c.a.size() == 4);
    c.a = new[1]; chk("rand array shrunk", !c.randomize() && c.a.size() == 1 && c.y == 77);
    c.k = 0; chk("rand array k=0", c.randomize() && c.a[0] == 77);
    c.c_a.constraint_mode(0);
    // rand 큐: q[size]를 읽어도 큐가 늘지 않는다
    c.c_r.constraint_mode(1); c.r = '{1, 2}; c.k = 2; c.y = 5;
    chk("rand queue k=size fails", !c.randomize()); chk("rand queue keeps its size", c.r.size() == 2 && c.y == 5);
    c.k = 1; chk("rand queue k=1", c.randomize() && c.y == c.r[1] && c.r.size() == 2);
    c.r.push_back(0); c.k = 2; chk("rand queue grown by the user", c.randomize() && c.y == c.r[2] && c.r.size() == 3);
    // 제약을 끄면 범위 밖 인덱스가 남아 있어도 성공한다
    c.k = 9; chk("still fails", !c.randomize()); c.c_r.constraint_mode(0); chk("constraint off", c.randomize());
    $display("%0d checks, %0d bad", n, bad);
    if (!bad) $display("PASS");
  end
endmodule
