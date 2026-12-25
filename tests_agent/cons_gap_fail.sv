// 엄격한 사슬의 자리 세기에서 풀 수 없는 경우: 값이 원소보다 하나 적은 범위, 고정 원소 사이의 자리가 모자람, 돌아오는 사슬, 8비트에 257개, 형의 끝에서 자리가 모자람. 실패하면 값은 그대로다. 그 뒤에 풀 수 있게 바꾸면 다시 풀린다.
class Ch #(int N = 300);
  rand int a[N]; int lo, hi; bit pin[N]; int pv[N]; bit loop;
  constraint c { foreach (a[i]) { a[i] >= lo; a[i] <= hi; if (i > 0) a[i] > a[i-1]; if (pin[i]) a[i] == pv[i]; } if (loop) a[0] > a[N-1]; }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < lo || a[i] > hi) n++; if (pin[i] && a[i] != pv[i]) n++; if (i > 0 && a[i] <= a[i-1]) n++; end return n; endfunction
endclass

class Bytes #(int N = 257);
  rand bit [7:0] a[N];
  constraint c { foreach (a[i]) if (i > 0) a[i] > a[i-1]; }
endclass

module top;
  initial begin
    Ch #(300) c; Bytes #(257) b; Bytes #(256) b2; int bad, fails, kept, was[300];
    c = new; bad = 0; fails = 0; kept = 1;
    c.lo = 0; c.hi = 100000; if (!c.randomize()) bad++; bad += c.bad(); was = c.a;
    c.lo = 10; c.hi = 308; if (!c.randomize()) fails++;                       // 값 299개
    foreach (was[i]) if (was[i] != c.a[i]) kept = 0;
    c.hi = 309; if (!c.randomize()) bad++; bad += c.bad();                    // 꼭 맞는다
    $display("range: bad=%0d fails=%0d kept=%0d", bad, fails, kept);

    bad = 0; fails = 0; kept = 1; c.lo = 0; c.hi = 100000; was = c.a;
    c.pin[50] = 1; c.pv[50] = 700; c.pin[60] = 1; c.pv[60] = 709; if (!c.randomize()) fails++;   // 사이에 9개가 들어갈 자리가 8개
    c.pv[60] = 500; if (!c.randomize()) fails++;                              // 뒤의 고정 값이 더 작다
    c.pv[60] = 710; c.pv[50] = 49; if (!c.randomize()) fails++;               // 앞에 50개가 들어갈 자리가 49개
    c.pv[50] = 99900; c.pv[60] = 99910; c.hi = 100148; if (!c.randomize()) fails++;   // 뒤에 239개가 들어갈 자리가 238개
    foreach (was[i]) if (was[i] != c.a[i]) kept = 0;
    c.hi = 100149; if (!c.randomize()) bad++; bad += c.bad();
    $display("pins: bad=%0d fails=%0d kept=%0d", bad, fails, kept);

    bad = 0; fails = 0; foreach (c.pin[i]) c.pin[i] = 0; c.hi = 100000;
    c.loop = 1; if (!c.randomize()) fails++;
    c.loop = 0; if (!c.randomize()) bad++; bad += c.bad();
    $display("loop: bad=%0d fails=%0d", bad, fails);

    bad = 0; fails = 0;
    c.hi = 32'sh7fff_ffff; c.lo = 32'sh7fff_ffff - 298; if (!c.randomize()) fails++;   // int의 끝까지 299개
    c.lo = 32'sh7fff_ffff - 299; if (!c.randomize()) bad++; bad += c.bad();
    c.lo = -32'sh8000_0000; c.hi = -32'sh8000_0000 + 298; if (!c.randomize()) fails++;
    c.hi = -32'sh8000_0000 + 299; if (!c.randomize()) bad++; bad += c.bad();
    $display("ends: bad=%0d fails=%0d", bad, fails);

    b = new; b2 = new; bad = 0; fails = 0;
    if (!b.randomize()) fails++;
    if (!b2.randomize()) bad++; foreach (b2.a[i]) if (b2.a[i] != i) bad++;
    $display("bytes: bad=%0d fails=%0d", bad, fails);
  end
endmodule
