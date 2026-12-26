// 한 배열에 걸린 두 합에서 호출 사이에 상태가 바뀌는 경우: 나누는 자리와 두 합의 목표를 정하는 상태 변수, constraint_mode로 끄고 켜는 앞쪽 합,
// rand_mode(0)로 굳힌 원소(굳은 값이 두 합에 그대로 든다), 바뀌는 배열 크기, 번갈아 푸는 두 객체, 같은 시드의 재현성.
class R;
  rand int a[]; int k, h, t;
  constraint r { foreach (a[i]) a[i] inside {[0:100]}; }
  constraint p { a.sum() with (item.index < k ? item : 0) == h; }
  constraint c { a.sum() == t; }
  function int half(); int s = 0; foreach (a[i]) if (i < k) s += a[i]; return s; endfunction
  function int check();
    int s = 0, bad = 0;
    foreach (a[i]) begin s += a[i]; if (a[i] < 0 || a[i] > 100) bad++; end
    return bad + (s != t) + (p.constraint_mode() && half() != h);
  endfunction
endclass
module top;
  initial begin
    R x, y; int bad, keep[256];
    x = new; x.a = new[256]; bad = 0;
    x.k = 128; x.h = 5000; x.t = 12000; if (!x.randomize() || x.check()) bad++;
    x.k = 100; if (!x.randomize() || x.check()) bad++;               // 나누는 자리만 옮긴다
    x.k = 37; x.h = 2000; if (!x.randomize() || x.check()) bad++;
    x.k = 200; x.h = 11000; if (!x.randomize() || x.check()) bad++;
    x.t = 11500; if (!x.randomize() || x.check()) bad++;             // 전체의 목표만 바꾼다
    x.h = 6000; if (!x.randomize() || x.check()) bad++;              // 앞쪽의 목표만 바꾼다
    x.k = 128; x.h = 5000; x.t = 12000; if (!x.randomize() || x.check()) bad++;   // 처음 상태로 돌아온다
    $display("moving split and targets %s", bad ? "FAIL" : "PASS");

    bad = 0; x.k = 128; x.h = 12800; x.t = 12900;
    if (!x.randomize() || x.check()) bad++;
    x.h = 12801; if (x.randomize()) bad++;                           // 앞 128개로 12801은 안 된다
    x.p.constraint_mode(0); if (!x.randomize() || x.check()) bad++;  // 앞쪽 합을 끄면 풀린다
    x.p.constraint_mode(1); if (x.randomize()) bad++;
    x.h = 3000; if (!x.randomize() || x.check()) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");

    bad = 0; x.k = 128; x.h = 6000; x.t = 13000; void'(x.randomize());
    foreach (keep[i]) keep[i] = x.a[i];
    for (int i = 0; i < 256; i += 4) x.a[i].rand_mode(0);            // 네 자리마다 하나를 굳힌다
    begin int f0, f1; f0 = 0; f1 = 0; for (int i = 0; i < 256; i += 4) if (i < 128) f0 += x.a[i]; else f1 += x.a[i];
      x.h = f0 + 4800; x.t = x.h + f1 + 4800; if (!x.randomize() || x.check()) bad++;
      for (int i = 0; i < 256; i += 4) if (x.a[i] != keep[i]) bad++;
      x.h = f0; x.t = f0 + f1 + 9600; if (!x.randomize() || x.check()) bad++;      // 열린 앞쪽은 모두 0, 열린 뒤쪽은 모두 100
      for (int i = 0; i < 256; i++) if (i % 4 && x.a[i] != (i < 128 ? 0 : 100)) bad++;
      x.h = f0 + 9601; if (x.randomize()) bad++; end                 // 열린 96개로 9601은 안 된다
    x.rand_mode(1);
    $display("rand_mode %s", bad ? "FAIL" : "PASS");

    bad = 0;
    for (int n = 62; n <= 66; n++) begin
      x.a = new[n]; x.k = 32; x.h = 1600; x.t = 1600 + (n - 32) * 30; if (!x.randomize() || x.check() || x.a.size() != n) bad++;
      x.k = n - 1; x.h = x.t - 100; if (!x.randomize() || x.check()) bad++;
      x.h = x.t - 101; if (x.randomize()) bad++;
    end
    $display("array size %s", bad ? "FAIL" : "PASS");

    bad = 0; y = new; y.a = new[100]; x.a = new[256];
    for (int i = 0; i < 4; i++) begin
      x.k = 128 + i; x.h = 6000 + 100 * i; x.t = 13000; if (!x.randomize() || x.check()) bad++;
      y.k = 50 - i; y.h = 1000 * i; y.t = 5000; if (!y.randomize() || y.check()) bad++;
    end
    $display("two objects %s", bad ? "FAIL" : "PASS");

    bad = 0; y.k = 50; y.h = 2500; y.t = 5200;
    y.srandom(77); void'(y.randomize()); foreach (y.a[i]) keep[i] = y.a[i];
    y.h = 2000; void'(y.randomize());
    y.h = 2500; y.srandom(77); void'(y.randomize());
    foreach (y.a[i]) if (keep[i] != y.a[i]) bad++;
    $display("same seed %s", bad || y.check() ? "FAIL" : "PASS");
  end
endmodule
