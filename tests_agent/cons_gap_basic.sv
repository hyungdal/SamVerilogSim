// 엄격한 사슬의 자리 세기(확인을 미루는 값 고르기에서 굳은 이웃 사이에 남은 원소 수만큼 범위를 좁힌다)의 기본 동작.
// 올라가는 int 1000개, 내려가는 부호 없는 32비트, 빠듯한 범위, 64비트 동적 배열, 견주기를 쓰는 네 가지 꼴(<, >, !(<=), !(>=)). 제약을 지키는지와 호출마다 값이 바뀌는지만 본다.
class Up #(int N = 1000);
  rand int a[N];
  constraint c { foreach (a[i]) if (i > 0) a[i] > a[i-1]; }
  function int bad(); int n = 0; foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) n++; return n; endfunction
endclass

class Down #(int N = 800);
  rand int unsigned a[N];
  constraint c { foreach (a[i]) if (i > 0) a[i] < a[i-1]; }
  function int bad(); int n = 0; foreach (a[i]) if (i > 0 && a[i] >= a[i-1]) n++; return n; endfunction
endclass

class Box #(int N = 600);     // 값 10001개에 원소 600개
  rand int a[N];
  constraint c { foreach (a[i]) { a[i] inside {[-5000:5000]}; if (i > 0) a[i] > a[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < -5000 || a[i] > 5000) n++; if (i > 0 && a[i] <= a[i-1]) n++; end return n; endfunction
endclass

class Wide;                   // 64비트 동적 배열
  rand longint q[];
  constraint c { foreach (q[i]) if (i > 0) q[i] > q[i-1]; }
  function int bad(); int n = 0; foreach (q[i]) if (i > 0 && q[i] <= q[i-1]) n++; return n; endfunction
endclass

class Forms #(int N = 500);   // 같은 뜻의 네 가지 꼴
  rand bit [15:0] a[N], b[N], d[N], e[N];
  constraint c { foreach (a[i]) if (i > 0) { a[i-1] < a[i]; b[i] > b[i-1]; !(d[i] <= d[i-1]); !(e[i-1] >= e[i]); } }
  function int bad(); int n = 0; foreach (a[i]) if (i > 0) begin if (a[i] <= a[i-1]) n++; if (b[i] <= b[i-1]) n++; if (d[i] <= d[i-1]) n++; if (e[i] <= e[i-1]) n++; end return n; endfunction
endclass

module top;
  initial begin
    Up #(1000) u; Down #(800) d; Box #(600) b; Wide w; Forms #(500) f; int bad, moved, was;
    u = new; bad = 0; moved = 0;
    repeat (6) begin was = u.a[500]; if (!u.randomize()) bad++; bad += u.bad(); if (u.a[500] != was) moved++; end
    $display("up: bad=%0d moved=%0d", bad, moved >= 5);
    d = new; bad = 0; moved = 0;
    repeat (6) begin was = d.a[400]; if (!d.randomize()) bad++; bad += d.bad(); if (d.a[400] != was) moved++; end
    $display("down: bad=%0d moved=%0d", bad, moved >= 5);
    b = new; bad = 0; moved = 0;
    repeat (8) begin was = b.a[300]; if (!b.randomize()) bad++; bad += b.bad(); if (b.a[300] != was) moved++; end
    $display("box: bad=%0d moved=%0d", bad, moved >= 5);
    w = new; w.q = new[400]; bad = 0;
    repeat (4) begin if (!w.randomize()) bad++; bad += w.bad(); end
    $display("wide: bad=%0d size=%0d", bad, w.q.size());
    f = new; bad = 0;
    repeat (4) begin if (!f.randomize()) bad++; bad += f.bad(); end
    $display("forms: bad=%0d", bad);
  end
endmodule
