// 뿌리가 굳지 않은 큰 합의 분포. 해마다 확률이 같으면(18.5) 합은 해가 많은 값에 몰린다.
// (1) 아무것도 막지 않는 합(`sum() == y`, y는 자유): 4비트 64개의 합은 평균 480, 표준편차 37쯤이고 원소의 값은 고르다. 고치기 전 빌드는 합이 훨씬 넓게 흩어진다.
// (2) 평균보다 한참 아래의 한계(`sum() < 100`): 합은 한계 바로 아래에 몰리되(해의 수가 한 칸마다 1.6배) 한 값만 나오지는 않는다. 위쪽 한계도 같다.
// (3) 평균을 담은 구간(`inside {[400:560]}`)은 가운데가 더 자주 나온다.
class A;
  rand bit [3:0] a[64]; rand int y; int sel;
  constraint c { a.sum() with (int'(item)) == y; }
  constraint k {
    sel == 1 -> y < 100;
    sel == 2 -> y > 860;
    sel == 3 -> y inside {[400:560]};
  }
endclass
module top;
  initial begin
    A a; int bad, s, n, near, cnt[16], lo, hi, mid; longint tot; int seen[int];
    a = new; bad = 0; n = 300; tot = 0; near = 0;
    repeat (n) begin
      if (!a.randomize()) bad++;
      s = 0; foreach (a.a[i]) begin s += a.a[i]; cnt[a.a[i]]++; end
      if (s != a.y) bad++; tot += s; if (s >= 480 - 37 && s <= 480 + 37) near++;
    end
    $display("free sum: valid %s", bad ? "FAIL" : "PASS");
    $display("free sum: mean %s", tot / n >= 465 && tot / n <= 495 ? "PASS" : "FAIL");
    $display("free sum: width %s", near >= n * 50 / 100 && near <= n * 85 / 100 ? "PASS" : "FAIL");   // 한 표준편차 안이 68%쯤
    lo = 1 << 30; hi = 0; foreach (cnt[v]) begin if (cnt[v] < lo) lo = cnt[v]; if (cnt[v] > hi) hi = cnt[v]; end
    $display("free sum: element values even %s", lo >= 800 && hi <= 2000 ? "PASS" : "FAIL");          // 값마다 1200쯤(양 끝 값이 1600쯤으로 조금 더 나온다: 마디 고르기의 근사)

    bad = 0; a.sel = 1; tot = 0; seen.delete();
    repeat (100) begin if (!a.randomize()) bad++; s = 0; foreach (a.a[i]) s += a.a[i]; if (s != a.y || !(s < 100)) bad++; tot += s; seen[s]++; end
    $display("far below the mean: valid %s", bad ? "FAIL" : "PASS");
    $display("far below the mean: near the limit %s", tot / 100 >= 92 && seen.size() >= 3 && seen[99] < 80 ? "PASS" : "FAIL");

    bad = 0; a.sel = 2; tot = 0; seen.delete();
    repeat (100) begin if (!a.randomize()) bad++; s = 0; foreach (a.a[i]) s += a.a[i]; if (s != a.y || !(s > 860)) bad++; tot += s; seen[s]++; end
    $display("far above the mean: valid %s", bad ? "FAIL" : "PASS");
    $display("far above the mean: near the limit %s", tot / 100 <= 868 && seen.size() >= 3 && seen[861] < 80 ? "PASS" : "FAIL");

    bad = 0; a.sel = 3; mid = 0; lo = 0;
    repeat (200) begin
      if (!a.randomize()) bad++; s = 0; foreach (a.a[i]) s += a.a[i]; if (s != a.y || s < 400 || s > 560) bad++;
      if (s >= 460 && s <= 500) mid++; if (s < 420 || s > 540) lo++;
    end
    $display("window around the mean: valid %s", bad ? "FAIL" : "PASS");
    $display("window around the mean: middle more often %s", mid > 2 * lo && mid >= 60 && lo >= 1 ? "PASS" : "FAIL");
  end
endmodule
