// 분포: 열린 원소가 둘이면 조합마다 확률이 같고(고르게 뽑는다), 셋이면 가운데 값이 더 자주 나오되 끝도 나온다(합이 21인 5~9 셋에서 한 원소의 값 5:6:7:8:9 = 3:4:5:4:3).
// 원소가 모두 열린 큰 합은 전처럼 평균 둘레에 몰리고, 합이 구간의 끝에 가까우면 끝 쪽에 몰린다(퍼짐을 넓히다가 원소가 양 끝으로 쏠리면 안 된다).
// 범위는 기대값에서 표준편차의 네 배 넘게 떨어뜨려 잡았다.
class D;
  rand int a[48]; int t; int lo[48], hi[48];
  constraint r { foreach (a[i]) a[i] inside {[lo[i]:hi[i]]}; }
  constraint c { a.sum() == t; }
  function void all(int l, int h); foreach (a[i]) begin lo[i] = l; hi[i] = h; end endfunction
endclass
class B;
  rand bit [7:0] a[256]; int t;
  constraint c { a.sum() with (int'(item)) == t; }
endclass
module top;
  initial begin
    D d = new; B b = new; int bad = 0, n[int], hi, lo, mid, x, tot;
    d.all(7, 7); d.lo[0] = 5; d.hi[0] = 9; d.lo[47] = 5; d.hi[47] = 9; d.t = 46 * 7 + 14;
    repeat (1000) begin if (!d.randomize()) bad++; n[d.a[0]]++; end
    for (int v = 5; v <= 9; v++) if (n[v] < 140 || n[v] > 260) bad++;   // 저마다 200 둘레
    $display("two open: uniform %s", bad ? "FAIL" : "PASS");
    bad = 0; n.delete();
    d.lo[20] = 5; d.hi[20] = 9; d.t = 45 * 7 + 21;
    repeat (1200) begin if (!d.randomize()) bad++; n[d.a[0]]++; n[d.a[20]]++; n[d.a[47]]++; end   // 세 원소를 합쳐 센다: 3600개에 568, 758, 947, 758, 568
    if (n[5] < 300 || n[9] < 300 || n[7] < 800 || n[7] > 1400 || n[6] < n[5] - 150 || n[8] < n[9] - 150) bad++;
    if (n[5] + n[6] + n[7] + n[8] + n[9] != 3600) bad++;
    $display("three open: middle more often, ends present %s", bad ? "FAIL" : "PASS");
    bad = 0; hi = 0; lo = 0; mid = 0;
    d.all(0, 100); d.t = 48 * 50;   // 모두 열린 합: 원소는 0~100에 넓게 퍼진다(양 끝에 몰리지 않는다)
    repeat (20) begin
      if (!d.randomize()) bad++;
      x = 0; foreach (d.a[i]) begin x += d.a[i]; if (d.a[i] <= 2 || d.a[i] >= 98) hi++; if (d.a[i] >= 25 && d.a[i] <= 75) mid++; if (d.a[i] < 20 || d.a[i] > 80) lo++; end
      if (x != d.t) bad++;
    end
    $display("all open: spread, not at the ends %s", bad || hi > 200 || mid < 300 || lo < 100 ? "FAIL" : "PASS");
    bad = 0; hi = 0; tot = 0;
    d.t = 48 * 3;   // 평균 3: 0~100의 아래 끝에 몰린다. 30을 넘는 원소는 거의 없다
    repeat (20) begin if (!d.randomize()) bad++; x = 0; foreach (d.a[i]) begin x += d.a[i]; if (d.a[i] > 30) hi++; if (d.a[i] == 0) tot++; end if (x != d.t) bad++; end
    $display("near the low end %s", bad || hi > 30 || tot < 60 || tot > 700 ? "FAIL" : "PASS");
    bad = 0; hi = 0; tot = 0;
    d.t = 48 * 97;   // 위 끝도 같다
    repeat (20) begin if (!d.randomize()) bad++; x = 0; foreach (d.a[i]) begin x += d.a[i]; if (d.a[i] < 70) hi++; if (d.a[i] == 100) tot++; end if (x != d.t) bad++; end
    $display("near the high end %s", bad || hi > 30 || tot < 60 || tot > 700 ? "FAIL" : "PASS");
    bad = 0; hi = 0; tot = 0;
    b.t = 256 * 16;   // 바이트 256개, 평균 16: 150을 넘는 값은 거의 없고 0은 드물다
    repeat (8) begin if (!b.randomize()) bad++; x = 0; foreach (b.a[i]) begin x += b.a[i]; if (b.a[i] > 150) hi++; if (b.a[i] == 0) tot++; end if (x != b.t) bad++; end
    $display("bytes with a small mean %s", bad || hi > 20 || tot > 600 ? "FAIL" : "PASS");
    bad = 0; n.delete();
    d.all(4, 4); for (int i = 0; i < 48; i += 4) begin d.lo[i] = 0; d.hi[i] = 8; end d.t = 36 * 4 + 12 * 4;   // 넷마다 하나씩 열둘이 열렸다
    repeat (100) begin if (!d.randomize()) bad++; for (int i = 0; i < 48; i += 4) n[d.a[i]]++; end
    for (int v = 0; v <= 8; v++) if (n[v] < 40) bad++;   // 1200개가 0~8에 고루(저마다 133 둘레, 끝은 조금 적다)
    $display("every fourth open %s", bad ? "FAIL" : "PASS");
  end
endmodule
