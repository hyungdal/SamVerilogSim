// 11.4.1: 복합 대입의 왼쪽 첨자는 한 번만 계산한다. 2-state 대상에는 x, z가 0으로 들어간다
class C; int v = 1; bit [3:0] two; endclass
module t;
  int a[4], n, q[$]; C o[2]; string s; bit [3:0] b; logic [3:0] l; byte d[string]; byte ch[4];
  function int idx(); return n++; endfunction
  function C obj(int i); n++; return o[i]; endfunction
  task put(output byte x); x = "Z"; endtask
  initial begin
    a[idx()] += 5; a[idx()]++; a[idx()] <<= 1; $display("%p %0d", a, n);
    o[0] = new; o[1] = new; n = 0; obj(1).v += 3; $display("%0d %0d %0d", o[0].v, o[1].v, n);
    {l, b} = 8'bx1z0_x1z1; $display("%b %b", l, b);
    {b, l} += 8'h0x; $display("%b %b", b, l);
    {o[0].two, l} <= 8'bzx11_zx01; #0 #1 $display("%b %b", o[0].two, l);
    s = "abc"; s[1] += 1; s['x] = "q"; s[7] = "q"; put(s[2]); $display("%s", s);
    d["k"] += 2; d["k"] *= 3; $display("%0d %0d", d["k"], d.size());
    ch = "hi"; $display("%s%s %0d %0d", ch[0], ch[1], ch[2], ch[3]);
  end
endmodule
