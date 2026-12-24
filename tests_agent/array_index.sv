// 7.12.4: 고정 배열의 item.index는 선언한 색인이다. 11.4.1: 복합 대입의 대상은 오른쪽보다 먼저 한 번 정한다
class C; C c; int v; endclass
module t;
  int a[5:7], b[2:-1], q[$], n[2][3]; C o, p;
  function int swap(); o.c = p; return 1; endfunction
  initial begin
    a = '{1, 2, 3}; b = '{4, 5, 6, 7}; q = a.find_index(x) with (x > 1); $display("%p", q);
    q = b.find_first_index with (item == 6); $display("%p", q); q = b.unique_index; $display("%p", q);
    $display("%0d %0d", b.sum with (item.index), a.sum(x) with (x * x.index()));
    n = '{'{1, 2, 3}, '{4, 5, 6}}; $display("%0d", n.sum with (item.sum with (item)));
    o = new; o.c = new; p = new; o.c.v = 5; p.v = 9; a[5] = 0; begin C first; first = o.c; o.c.v += swap(); $display("%0d %0d", first.v, p.v); end
  end
endmodule
