// unique와 합의 정렬된 쪽 값을 셈으로 뽑기(CS::guide, walkSet)의 기본 동작: 가장 작은 합보다 조금 큰 합이 걸린 큰 배열.
// 8비트 100개(가장 작은 합 + 300)를 세 번, 10비트 50개(+ 75), 16비트 30개(+ 5), 부호 있는 7비트 70개(+ 20)를 두 번씩 푼다.
// 제약이 맞는지, 호출마다 답이 달라지는지 본다. 지금 2초쯤 걸리고, 고치기 전 빌드는 30초 안에 끝나지 않는다.
class U #(int N = 4, int W = 4);
  rand bit [W-1:0] a[N]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
endclass
class S;
  rand bit signed [6:0] a[70]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
  function bit ok();
    int t; t = 0;
    foreach (a[i]) begin t += a[i]; foreach (a[j]) if (i < j && a[i] == a[j]) return 0; end
    return t == k;
  endfunction
endclass
module top;
  initial begin
    U #(100, 8) b; U #(50, 10) c; U #(30, 16) d; S s; int bad, same; bit [7:0] pb[100]; bit [9:0] pc[50]; bit [15:0] pd[30]; bit signed [6:0] ps[70];
    b = new; bad = 0; same = 0; b.k = 4950 + 300;
    repeat (3) begin if (!b.randomize() || !b.ok()) bad++; if (b.a == pb) same++; pb = b.a; end
    $display("100 x 8 bits %s", bad || same ? "FAIL" : "PASS");
    c = new; bad = 0; same = 0; c.k = 1225 + 75;
    repeat (2) begin if (!c.randomize() || !c.ok()) bad++; if (c.a == pc) same++; pc = c.a; end
    $display("50 x 10 bits %s", bad || same ? "FAIL" : "PASS");
    d = new; bad = 0; same = 0; d.k = 435 + 5;
    repeat (2) begin if (!d.randomize() || !d.ok()) bad++; if (d.a == pd) same++; pd = d.a; end
    $display("30 x 16 bits %s", bad || same ? "FAIL" : "PASS");
    s = new; bad = 0; same = 0; s.k = -2065 + 20;
    repeat (2) begin if (!s.randomize() || !s.ok()) bad++; if (s.a == ps) same++; ps = s.a; foreach (s.a[i]) if (s.a[i] > 26) bad++; end
    $display("70 x signed 7 bits %s", bad || same ? "FAIL" : "PASS");
  end
endmodule
