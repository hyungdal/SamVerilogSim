// 확인을 미루는 값 고르기에서 호출 사이에 상태가 바뀌는 경우: 한계인 상태 변수, 고정한 원소, 배열 크기, constraint_mode, rand_mode, 같은 시드의 재현성.
// 결과는 시드와 상태로만 정해져야 한다: 사이에 다른 호출(막다른 값이 나와 다시 푸는 호출 포함)이 끼어도 같은 시드는 같은 값을 낸다.
class St #(int N = 400);
  rand int a[]; int lo, hi; bit down; bit pin[int]; int val[int];
  constraint lim { foreach (a[i]) { a[i] >= lo; a[i] <= hi; } }
  constraint ord { foreach (a[i]) if (i > 0) { if (down) a[i] <= a[i-1]; else a[i] >= a[i-1]; } }
  constraint fix { foreach (a[i]) if (pin.exists(i)) a[i] == val[i]; }
  function new(); a = new[N]; endfunction
  function int bad(bit ordered = 1); int n = 0;
    foreach (a[i]) begin
      if (a[i] < lo || a[i] > hi) n++;
      if (ordered && i > 0 && (down ? a[i] > a[i-1] : a[i] < a[i-1])) n++;
      if (pin.exists(i) && a[i] != val[i]) n++;
    end
    return n; endfunction
endclass

class Strict #(int N = 700);   // 엄격한 사슬: 막다른 값이 나와 다시 푸는 호출이 섞인다
  rand int a[N];
  constraint c { foreach (a[i]) if (i > 0) a[i] > a[i-1]; }
  function int bad(); int n = 0; foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) n++; return n; endfunction
endclass

class Half #(int N = 300);     // 두 배열 가운데 하나를 rand_mode로 끈다: 꺼진 쪽은 상태가 되어 다른 쪽의 한계가 된다
  rand int a[N], b[N];
  constraint c { foreach (a[i]) { if (i > 0) a[i] >= a[i-1]; a[i] <= b[i]; } foreach (b[i]) if (i > 0) b[i] >= b[i-1]; }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] > b[i]) n++; if (i > 0 && (a[i] < a[i-1] || b[i] < b[i-1])) n++; end return n; endfunction
endclass

module top;
  initial begin
    St #(400) s; Strict #(700) t; Half #(300) h; int bad, same, diff, keep[], keep2[], unsorted;
    s = new; bad = 0;
    // 한계가 호출마다 바뀐다: 넓은 범위, 음수만, 한 값, 다시 넓게
    s.lo = -2000000000; s.hi = 2000000000; if (!s.randomize()) bad++; bad += s.bad();
    s.lo = -2000000000; s.hi = -1999999000; if (!s.randomize()) bad++; bad += s.bad();
    s.lo = 42; s.hi = 42; if (!s.randomize()) bad++; bad += s.bad();
    s.lo = 0; s.hi = 2000000000; s.down = 1; if (!s.randomize()) bad++; bad += s.bad();
    $display("limits: bad=%0d", bad);

    // 고정한 원소가 생겼다 없어진다. 고정한 값이 이웃의 범위를 좁힌다
    bad = 0; s.down = 0; s.lo = -1000000; s.hi = 1000000;
    s.pin[100] = 1; s.val[100] = -5; s.pin[101] = 1; s.val[101] = -5; s.pin[300] = 1; s.val[300] = 9;
    repeat (2) begin if (!s.randomize()) bad++; bad += s.bad(); end
    s.val[100] = -1000000; s.val[101] = 1000000; s.val[300] = 1000000;   // 앞쪽 100개는 가장 작은 값, 101번부터 300번까지는 가장 큰 값뿐이다
    if (!s.randomize()) bad++; bad += s.bad();
    s.pin.delete(); s.val.delete();
    if (!s.randomize()) bad++; bad += s.bad();
    $display("pins: bad=%0d", bad);

    // 크기가 바뀐다: 큰 배열, 빈 배열, 작은 배열, 다시 큰 배열
    bad = 0;
    begin int sz[5] = '{400, 0, 3, 900, 1}; foreach (sz[j]) begin s.a = new[sz[j]]; if (!s.randomize()) bad++; bad += s.bad(); if (s.a.size() != sz[j]) bad++; end end
    $display("sizes: bad=%0d", bad);

    // 순서 제약을 껐다 켠다: 끄면 원소가 서로 무관하다(400개가 우연히 정렬될 일은 없다)
    bad = 0; unsorted = 0; s.a = new[400]; s.lo = -1000000; s.hi = 1000000;
    s.ord.constraint_mode(0); if (!s.randomize()) bad++; bad += s.bad(0); foreach (s.a[i]) if (i > 0 && s.a[i] < s.a[i-1]) unsorted = 1;
    s.ord.constraint_mode(1); if (!s.randomize()) bad++; bad += s.bad();
    $display("mode: bad=%0d unsorted=%0d", bad, unsorted);

    // 같은 시드는 같은 값: 사이에 다른 객체의 호출과 한계가 다른 호출이 끼어도 같다
    bad = 0; same = 1; diff = 0; t = new;
    s.srandom(123); if (!s.randomize()) bad++; keep = s.a;
    repeat (2) begin if (!t.randomize()) bad++; bad += t.bad(); end
    s.lo = 5; s.hi = 6; if (!s.randomize()) bad++; bad += s.bad(); s.lo = -1000000; s.hi = 1000000;
    s.srandom(123); if (!s.randomize()) bad++; foreach (s.a[i]) if (s.a[i] != keep[i]) same = 0;
    s.srandom(124); if (!s.randomize()) bad++; foreach (s.a[i]) if (s.a[i] != keep[i]) diff = 1;
    $display("seed: bad=%0d same=%0d diff=%0d", bad, same, diff);

    // 엄격한 사슬도 같은 시드는 같은 값(다시 푸는 호출이든 아니든)
    bad = 0; same = 1;
    for (int sd = 1; sd <= 3; sd++) begin
      t.srandom(sd); if (!t.randomize()) bad++; bad += t.bad(); keep2 = new[700]; foreach (t.a[i]) keep2[i] = t.a[i];
      if (!s.randomize()) bad++;
      t.srandom(sd); if (!t.randomize()) bad++; foreach (t.a[i]) if (t.a[i] != keep2[i]) same = 0;
    end
    $display("strict: bad=%0d same=%0d", bad, same);

    // rand_mode: 꺼진 배열은 상태다
    h = new; bad = 0;
    if (!h.randomize()) bad++; bad += h.bad();
    h.b.rand_mode(0); keep = new[300]; foreach (h.b[i]) keep[i] = h.b[i];
    repeat (2) begin if (!h.randomize()) bad++; bad += h.bad(); foreach (h.b[i]) if (h.b[i] != keep[i]) bad++; end
    h.b.rand_mode(1); h.a.rand_mode(0); foreach (h.a[i]) keep[i] = h.a[i];
    repeat (2) begin if (!h.randomize()) bad++; bad += h.bad(); foreach (h.a[i]) if (h.a[i] != keep[i]) bad++; end
    h.a.rand_mode(1); if (!h.randomize()) bad++; bad += h.bad();
    $display("half: bad=%0d", bad);
  end
endmodule
