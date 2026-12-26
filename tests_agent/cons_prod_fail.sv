// product()의 마디를 셈으로 굳히기에서 풀 수 없는 제약(세션 47). 마디의 값 집합이 실제 값을 모두 담으므로 뿌리가 가질 수 있는 값이 없으면 풀이 없이 실패한다
// (전에는 풀이기가 한도까지 돌았다: 1~4인 int 40개의 `product() == 7`이 30초를 넘겼다). 만들 수 없는 소인수, 범위 밖의 값, 부호가 안 맞는 값, 다른 제약과 부딪히는 값, x가 낀 목표.
// 실패한 뒤에 풀 수 있는 목표로 바꾸면 다시 풀려야 하고, 실패한 호출은 원소를 바꾸지 않는다.
class C;
  rand int a[40]; logic [31:0] t;
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { a.product() == t; }
endclass
class N;   // 음수가 홀수 개여야 하는데 음수가 될 수 있는 원소가 둘뿐이고 둘은 같아야 한다
  rand int a[20];
  constraint r { foreach (a[i]) if (i < 2) a[i] inside {[-2:2]}; else a[i] inside {[1:3]}; a[0] == a[1]; }
  constraint c { a.product() == -72; }
endclass
class K;   // 다른 제약과 부딪힌다: a[0]이 3이면 2의 거듭제곱이 될 수 없다
  rand int a[40]; int t;
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; a[0] == 3; }
  constraint c { a.product() == t; }
endclass
class R;   // 곱의 범위가 비어 있다: 2~3 서른 개의 곱은 2^30 이상이다(64비트에서 잘리지 않는다)
  rand bit [3:0] a[30];
  constraint r { foreach (a[i]) a[i] inside {[2:3]}; }
  constraint c { a.product() with (longint'(item)) < 1 << 30; a.product() with (longint'(item)) > 0; }
endclass
class H;   // 원소가 가질 수 없는 값(구간 가운데의 구멍): 1과 3만으로는 2의 거듭제곱을 만들 수 없다
  rand int a[40]; int t;
  constraint r { foreach (a[i]) { a[i] inside {[1:4]}; a[i] != 2; a[i] != 4; } }
  constraint c { a.product() == t; }
endclass
module top;
  C c = new; N n = new; K k = new; R r = new; H h = new; int bad; int keep[40]; longint p;
  initial begin
    bad = 0; c.t = 1 << 20; if (!c.randomize()) bad++; foreach (c.a[i]) keep[i] = c.a[i];
    c.t = 7; if (c.randomize()) bad++; c.t = 5 << 10; if (c.randomize()) bad++; c.t = 11 * 13; if (c.randomize()) bad++;
    foreach (c.a[i]) if (c.a[i] != keep[i]) bad++;
    $display("prime factor that cannot be made %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 0; if (!c.randomize()) bad++;   // 0은 된다: 참값이 2^32의 배수다
    c.t = 32'h8000_0001; if (c.randomize()) bad++; c.t = -32'sd4; if (c.randomize()) bad++;
    c.t = 1 << 20; if (!c.randomize()) bad++; p = 1; foreach (c.a[i]) p *= c.a[i]; if (p != 1 << 20) bad++;
    $display("value out of reach, then solvable again %s", bad ? "FAIL" : "PASS");
    bad = 0; c.t = 'x; if (c.randomize()) bad++; c.t = 32'bx000; if (c.randomize()) bad++; c.t = 8; if (!c.randomize()) bad++;
    $display("x in the target %s", bad ? "FAIL" : "PASS");
    bad = 0; if (n.randomize()) bad++;
    $display("sign cannot match %s", bad ? "FAIL" : "PASS");
    bad = 0; k.t = 1 << 20; if (k.randomize()) bad++; k.t = 3 << 20; if (!k.randomize() || k.a[0] != 3) bad++;
    p = 1; foreach (k.a[i]) p *= k.a[i]; if (p != 3 << 20) bad++;
    $display("conflict with another constraint %s", bad ? "FAIL" : "PASS");
    bad = 0; if (r.randomize()) bad++;
    $display("empty range of the product %s", bad ? "FAIL" : "PASS");
    bad = 0; h.t = 1 << 20; if (h.randomize()) bad++; h.t = 81; if (!h.randomize()) bad++;
    p = 1; foreach (h.a[i]) begin p *= h.a[i]; if (h.a[i] != 1 && h.a[i] != 3) bad++; end if (p != 81) bad++;
    $display("values missing inside the range %s", bad ? "FAIL" : "PASS");
  end
endmodule
