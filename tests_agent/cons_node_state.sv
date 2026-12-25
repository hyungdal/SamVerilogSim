// 마디를 먼저 굳히는 풀이와 호출 사이의 상태: 바뀌는 목표 합, 원소의 위쪽 한계(상태 변수), constraint_mode로 끄고 켜는 범위와 합,
// rand_mode로 상태가 된 원소(트리의 항이 상수가 된다), 바뀌는 배열 크기, x가 든 목표(실패하고 값이 남는다)와 회복, 두 객체를 번갈아 푸는 경우.
// 같은 제약을 다시 펼 때 지난 호출의 기록(Memo)을 쓰므로, 준비 절(구간, 올림)이 다음 호출에 남아 틀린 답을 내지 않는지도 여기서 본다.
class St;
  rand bit [7:0] a[]; integer t; int hi, n;
  constraint z { a.size() == n; }
  constraint r { foreach (a[i]) a[i] <= hi; }
  constraint c { a.sum() with (int'(item)) == t; }
  function int check(); int s = 0, bad = 0; foreach (a[i]) begin s += a[i]; if (a[i] > hi) bad++; end return bad + (s != t) + (a.size() != n); endfunction
endclass
class Arr;   // 원소 몇 개를 rand_mode로 꺼서 상태로 만든다
  rand bit [7:0] o[160]; int t;
  constraint c { o.sum() with (int'(item)) == t; }
  function int sum(); int s = 0; foreach (o[i]) s += o[i]; return s; endfunction
endclass
module top;
  initial begin
    St s, s2; Arr ar; int bad, keep;
    s = new; bad = 0; s.n = 400; s.hi = 255;
    s.t = 1000; if (!s.randomize() || s.check()) bad++;
    s.t = 90000; if (!s.randomize() || s.check()) bad++;    // 같은 제약, 다른 목표
    s.t = 1000; if (!s.randomize() || s.check()) bad++;
    s.t = 102000; if (!s.randomize() || s.check()) bad++;   // 모두 255
    $display("target changes %s", bad ? "FAIL" : "PASS");

    bad = 0;
    s.hi = 20; s.t = 8000; if (!s.randomize() || s.check()) bad++;   // 한계가 줄어 모두 20
    s.t = 8001; if (s.randomize()) bad++;                            // 한계 20으로는 안 된다
    s.hi = 21; if (!s.randomize() || s.check()) bad++;               // 한계를 올리면 된다
    s.hi = 0; s.t = 0; if (!s.randomize() || s.check()) bad++;
    s.hi = 255; s.t = 50000; if (!s.randomize() || s.check()) bad++;
    $display("bound changes %s", bad ? "FAIL" : "PASS");

    bad = 0;
    s.hi = 3; s.t = 50000; if (s.randomize()) bad++;
    s.r.constraint_mode(0); if (!s.randomize()) bad++; s.hi = 255; if (s.check()) bad++;   // 범위를 끄면 풀린다
    s.r.constraint_mode(1); s.hi = 130; s.t = 51000; if (!s.randomize() || s.check()) bad++;
    s.c.constraint_mode(0); s.hi = 7; if (!s.randomize()) bad++; foreach (s.a[i]) if (s.a[i] > 7) bad++;   // 합을 끄면 범위만 지킨다
    s.c.constraint_mode(1); s.t = 2800; if (!s.randomize() || s.check()) bad++;
    $display("constraint_mode %s", bad ? "FAIL" : "PASS");

    bad = 0; s.hi = 255;
    for (int k = 0; k < 4; k++) begin s.n = 60 + k * 190; s.t = s.n * 100; if (!s.randomize() || s.check()) bad++; end   // 크기 60, 250, 440, 630
    s.n = 33; s.t = 33 * 255; if (!s.randomize() || s.check()) bad++;
    s.n = 500; s.t = 77; if (!s.randomize() || s.check()) bad++;
    $display("size changes %s", bad ? "FAIL" : "PASS");

    bad = 0; s.n = 300; s.t = 30000; if (!s.randomize() || s.check()) bad++;
    keep = s.a[123];
    s.t = 'x; if (s.randomize()) bad++; if (s.a[123] != keep) bad++;   // x인 목표: 실패하고 값이 남는다
    s.t = 30001; if (!s.randomize() || s.check()) bad++;
    s2 = new; s2.n = 300; s2.hi = 100;
    repeat (2) begin   // 같은 클래스의 두 객체를 번갈아
      s2.t = 30000; if (!s2.randomize() || s2.check()) bad++;   // 모두 100
      s.t = 76500; if (!s.randomize() || s.check()) bad++;      // 모두 255
    end
    $display("x target, two objects %s", bad ? "FAIL" : "PASS");

    ar = new; bad = 0;
    ar.t = 20000; if (!ar.randomize() || ar.sum() != 20000) bad++;
    foreach (ar.o[i]) if (i % 4 == 0) begin ar.o[i] = 250; ar.o[i].rand_mode(0); end   // 40개는 250으로 고정: 그것만으로 10000
    ar.t = 10000; if (!ar.randomize() || ar.sum() != 10000) bad++;
    foreach (ar.o[i]) if (i % 4 == 0 && ar.o[i] != 250) bad++;
    foreach (ar.o[i]) if (i % 4 != 0 && ar.o[i] != 0) bad++;
    ar.t = 9999; if (ar.randomize()) bad++;                      // 고정된 것만으로 넘는다
    ar.t = 40600; if (!ar.randomize() || ar.sum() != 40600) bad++;   // 나머지 120개가 모두 255
    foreach (ar.o[i]) if (i % 4 == 0) ar.o[i].rand_mode(1);
    ar.t = 3; if (!ar.randomize() || ar.sum() != 3) bad++;
    $display("rand_mode %s", bad ? "FAIL" : "PASS");
  end
endmodule
