// product()의 마디를 셈으로 굳히기(세션 47)의 기본 동작. 원소가 많은 곱은 값을 고를 때마다 풀이기가 한도를 넘겨 1~4인 int 40개의 `product() == 2^20`이 세 번에 6초였다.
// 여기서는 답이 맞는지(곱을 다시 계산), 원소가 제 범위에 있는지, 호출마다 다른 답이 나오는지를 본다. 뿌리가 굳은 곱, 부호 있는 곱, 64비트 곱, 값이 열린 곱, 난수 변수와 같은 곱.
class A;
  rand int a[40];
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { a.product() == 1 << 20; }
endclass
class S;   // 부호 있는 원소: -3~3 열두 개의 곱이 음수
  rand int a[12];
  constraint r { foreach (a[i]) a[i] inside {[-3:3]}; }
  constraint c { a.product() == -5184; }
endclass
class W;   // 4비트 원소 100개를 64비트로 곱한다
  rand bit [3:0] a[100];
  constraint r { foreach (a[i]) a[i] inside {[1:2]}; }
  constraint c { a.product() with (64'(item)) == 64'd1 << 50; }
endclass
class O;   // 곱의 값이 구간에 열려 있다
  rand int a[40];
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { a.product() < 100000; a.product() > 50000; }
endclass
class Y;   // 곱이 다른 난수 변수와 같다
  rand int a[24]; rand int y;
  constraint r { foreach (a[i]) a[i] inside {[1:3]}; }
  constraint c { a.product() == y; y inside {[1000:3000]}; }
endclass
module top;
  A x = new; S s = new; W w = new; O o = new; Y y = new; int bad, diff; int prev[40]; longint p;
  initial begin
    bad = 0; diff = 0;
    repeat (4) begin
      if (!x.randomize()) bad++;
      p = 1; foreach (x.a[i]) begin p *= x.a[i]; if (x.a[i] < 1 || x.a[i] > 4) bad++; if (x.a[i] != prev[i]) diff++; prev[i] = x.a[i]; end
      if (p != 1 << 20) bad++;
    end
    $display("fixed root %s", bad ? "FAIL" : "PASS");
    $display("answers differ between calls %s", diff > 60 ? "PASS" : "FAIL");
    bad = 0;
    repeat (4) begin
      if (!s.randomize()) bad++;
      p = 1; foreach (s.a[i]) begin p *= s.a[i]; if (s.a[i] < -3 || s.a[i] > 3) bad++; end
      if (p != -5184) bad++;
    end
    $display("signed elements %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (4) begin
      if (!w.randomize()) bad++;
      p = 1; foreach (w.a[i]) begin p *= w.a[i]; if (w.a[i] < 1 || w.a[i] > 2) bad++; end
      if (p != 64'd1 << 50) bad++;
    end
    $display("64-bit product %s", bad ? "FAIL" : "PASS");
    bad = 0; diff = 0;
    repeat (16) begin
      if (!o.randomize()) bad++;
      p = 1; foreach (o.a[i]) begin p *= o.a[i]; if (o.a[i] < 1 || o.a[i] > 4) bad++; end
      if (p <= 50000 || p >= 100000) bad++;
      if (p != prev[0]) diff++; prev[0] = int'(p);
    end
    $display("open root %s", bad ? "FAIL" : "PASS");
    $display("open root takes several values %s", diff >= 3 ? "PASS" : "FAIL");
    bad = 0;
    repeat (4) begin
      if (!y.randomize()) bad++;
      p = 1; foreach (y.a[i]) begin p *= y.a[i]; if (y.a[i] < 1 || y.a[i] > 3) bad++; end
      if (p != y.y || y.y < 1000 || y.y > 3000) bad++;
    end
    $display("root is a random variable %s", bad ? "FAIL" : "PASS");
  end
endmodule
