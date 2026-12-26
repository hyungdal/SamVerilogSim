// product()의 마디를 셈으로 굳히기와 다른 기능의 조합(세션 47). 셈은 곱 제약만 보고 값을 굳히므로, 다른 제약이 원소를 묶으면 굳힌 값이 막다른 길일 수 있다:
// 그때는 이 방식을 끄고 다시 풀어 답이 맞아야 한다(같은 배열의 합, 이웃 원소의 순서, unique). soft, dist, randc, solve-before가 있으면 처음부터 쓰지 않는다. 조건 아래의 곱, 한 배열의 두 곱, 제약 안의 함수 호출.
class SumP;   // 같은 배열에 곱과 합: 2^10이면서 합이 28이려면 4가 2개, 2가 6개, 1이 8개다(4a + 2b + c = 28, 2a + b = 10, a + b + c = 16)
  rand int a[16];
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { a.product() == 1024; a.sum() == 28; }
endclass
class Ord;   // 이웃 원소의 순서
  rand int a[12];
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; foreach (a[i]) if (i) a[i] >= a[i - 1]; }
  constraint c { a.product() == 256; }
endclass
class Uq;
  rand bit [3:0] a[4];
  constraint r { unique {a}; foreach (a[i]) a[i] inside {[1:9]}; }
  constraint c { a.product() with (int'(item)) == 2 * 3 * 4 * 5; }
endclass
class Soft;   // soft가 지켜질 수 있으면 지켜야 한다
  rand int a[20];
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { a.product() == 4096; soft a[0] == 4; soft a[19] == 1; soft a[3] == a[4]; }
endclass
class Dist;
  rand int a[20];
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { a.product() == 4096; a[0] dist {1 := 1, 4 := 1}; }
endclass
class Cyc;   // randc 변수가 원소 하나를 정한다: k + 1이 3이면 2^10을 만들 수 없으므로 세 번에 0, 1, 3이 한 번씩 나온다
  rand int a[10]; randc bit [1:0] k;
  constraint c { foreach (a[i]) a[i] inside {[1:4]}; a.product() * (k + 1) == 1024 * (k + 1); a[0] == k + 1; }
endclass
class Sb;
  rand int a[20]; rand bit m;
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { solve m before a; m -> a.product() == 4096; !m -> a.product() == 729; }
endclass
class Two;   // 앞 절반과 뒤 절반의 곱이 따로 걸려 있고 전체의 곱도 걸려 있다
  rand int a[16];
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { a.product() with (item.index < 8 ? item : 1) == 64; a.product() with (item.index < 8 ? 1 : item) == 81; a.product() == 64 * 81; }
endclass
class Fn;
  rand int a[12]; rand int n;
  function int twice(int x); return 2 * x; endfunction
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; n inside {3, 4, 6}; }   // 인자 n을 먼저 정하므로(18.5.12) 5는 넣지 않는다: 2 * 5 * 32는 1~4의 곱이 아니라 실패한다
  constraint c { a.product() == twice(n) * 32; }
endclass
module top;
  SumP sp = new; Ord od = new; Uq uq = new; Soft so = new; Dist di = new; Cyc cy = new; Sb sb = new; Two tw = new; Fn fn = new;
  int bad, s, seen, m1; longint p, q;
  initial begin
    bad = 0;
    repeat (3) begin
      if (!sp.randomize()) bad++;
      p = 1; s = 0; foreach (sp.a[i]) begin p *= sp.a[i]; s += sp.a[i]; end
      if (p != 1024 || s != 28) bad++;
    end
    $display("product and sum of one array %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!od.randomize()) bad++;
      p = 1; foreach (od.a[i]) begin p *= od.a[i]; if (i && od.a[i] < od.a[i - 1]) bad++; end
      if (p != 256) bad++;
    end
    $display("ordered elements %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!uq.randomize()) bad++;
      p = 1; foreach (uq.a[i]) begin p *= uq.a[i]; foreach (uq.a[j]) if (i != j && uq.a[i] == uq.a[j]) bad++; end
      if (p != 120) bad++;
    end
    $display("unique elements %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!so.randomize()) bad++;
      p = 1; foreach (so.a[i]) p *= so.a[i];
      if (p != 4096 || so.a[0] != 4 || so.a[19] != 1 || so.a[3] != so.a[4]) bad++;
    end
    $display("soft constraints %s", bad ? "FAIL" : "PASS");
    bad = 0; seen = 0;
    repeat (12) begin
      if (!di.randomize()) bad++;
      p = 1; foreach (di.a[i]) p *= di.a[i];
      if (p != 4096 || (di.a[0] != 1 && di.a[0] != 4)) bad++;
      seen |= di.a[0];
    end
    $display("dist on an element %s", bad || seen != 5 ? "FAIL" : "PASS");
    bad = 0; seen = 0;
    repeat (3) begin
      if (!cy.randomize()) bad++;
      p = 1; foreach (cy.a[i]) p *= cy.a[i];
      if (p != 1024 || cy.a[0] != cy.k + 1) bad++;
      seen |= 1 << cy.k;
    end
    $display("randc element %s", bad || seen != 11 ? "FAIL" : "PASS");
    bad = 0; m1 = 0;
    repeat (40) begin
      if (!sb.randomize()) bad++;
      p = 1; foreach (sb.a[i]) p *= sb.a[i];
      if (p != (sb.m ? 4096 : 729)) bad++;
      m1 += sb.m;
    end
    $display("solve before %s", bad || m1 < 8 || m1 > 32 ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!tw.randomize()) bad++;
      p = 1; q = 1; foreach (tw.a[i]) if (i < 8) p *= tw.a[i]; else q *= tw.a[i];
      if (p != 64 || q != 81) bad++;
    end
    $display("two products of one array %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!fn.randomize()) bad++;
      p = 1; foreach (fn.a[i]) p *= fn.a[i];
      if (p != 64 * fn.n || fn.n < 3 || fn.n > 6 || fn.n == 5) bad++;
    end
    $display("function call in the constraint %s", bad ? "FAIL" : "PASS");
  end
endmodule
