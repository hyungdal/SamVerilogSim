// 한 배열에 걸린 두 합의 분포: 두 합이 평균일 때 원소의 값이 고르게 나오는지(0~15의 모든 값, 끝 값에 몰리지 않는다), 앞쪽과 뒤쪽의 원소 평균이 저마다의 몫을 따르는지,
// 자리마다 평균이 비슷한지, 원소 둘씩만 열린 합의 모든 조합, 값이 열린 앞쪽 합이 여러 값을 갖는지, 짝수 자리의 합이 걸렸을 때 홀수 자리도 퍼지는지.
class D;
  rand bit [3:0] a[64]; int h, t;
  constraint c { a.sum() with (item.index < 32 ? int'(item) : 0) == h; a.sum() with (int'(item)) == t; }
endclass
class P;
  rand int a[64]; int h, t;
  constraint r { foreach (a[i]) if (i == 3 || i == 20 || i == 40 || i == 60) a[i] inside {[5:9]}; else a[i] == 10; }
  constraint c { a.sum() with (item.index < 32 ? item : 0) == h; a.sum() == t; }
endclass
class V;
  rand bit [3:0] a[64];
  constraint c { a.sum() with (item.index % 2 == 0 ? int'(item) : 0) == 160; a.sum() with (int'(item)) == 500; }
endclass
class W;
  rand int a[64];
  constraint r { foreach (a[i]) a[i] inside {[0:15]}; }
  constraint c { a.sum() with (item.index < 32 ? item : 0) inside {[200:280]}; a.sum() == 480; }
endclass
module top;
  initial begin
    D d; P p; V v; W w; int bad, cnt[16], pos[64], n;
    d = new; d.h = 240; d.t = 480; bad = 0; n = 300;
    repeat (n) begin void'(d.randomize()); foreach (d.a[i]) begin cnt[d.a[i]]++; pos[i] += d.a[i]; end end
    foreach (cnt[k]) if (cnt[k] < n * 64 / 16 / 2 || cnt[k] > n * 64 / 16 * 2) bad++;     // 값마다 고른 몫(1200)의 절반과 두 배 사이
    foreach (pos[i]) if (pos[i] < n * 6 || pos[i] > n * 9) bad++;                        // 자리마다 평균 7.5 둘레
    $display("uniform values %s", bad ? "FAIL" : "PASS");

    bad = 0; d.h = 120; d.t = 480; foreach (pos[i]) pos[i] = 0; n = 100;                  // 앞쪽 평균 3.75, 뒤쪽 평균 11.25
    repeat (n) begin void'(d.randomize()); foreach (d.a[i]) pos[i] += d.a[i]; end
    foreach (pos[i]) if (i < 32 ? (pos[i] < n * 2 || pos[i] > n * 6) : (pos[i] < n * 9 || pos[i] > n * 13)) bad++;
    $display("each side follows its share %s", bad ? "FAIL" : "PASS");

    p = new; p.h = 300 + 14; p.t = 600 + 28; bad = 0;                                     // 앞쪽의 열린 둘이 합 14, 뒤쪽의 열린 둘이 합 14
    begin int c0[10], c1[10]; n = 400;
      repeat (n) begin if (!p.randomize() || p.a[3] + p.a[20] != 14 || p.a[40] + p.a[60] != 14) bad++; c0[p.a[3]]++; c1[p.a[40]]++; end
      for (int k = 5; k <= 9; k++) if (c0[k] < n / 5 / 2 || c0[k] > n / 5 * 2 || c1[k] < n / 5 / 2 || c1[k] > n / 5 * 2) bad++; end
    $display("two open elements on each side %s", bad ? "FAIL" : "PASS");

    w = new; bad = 0;
    begin int seen[int], lo, hi; lo = 1000; hi = 0;
      repeat (60) begin int s; void'(w.randomize()); s = 0; foreach (w.a[i]) if (i < 32) s += w.a[i]; seen[s] = 1; if (s < lo) lo = s; if (s > hi) hi = s; if (!(s inside {[200:280]})) bad++; end
      if (seen.size() < 15 || lo > 235 || hi < 245) bad++; end                           // 여러 값이 나오고 가운데(240)의 양쪽에 걸친다
    $display("open first sum takes many values %s", bad ? "FAIL" : "PASS");

    v = new; bad = 0; foreach (cnt[k]) cnt[k] = 0; n = 100;
    begin int ev, od, ext; ev = 0; od = 0; ext = 0;
      repeat (n) begin void'(v.randomize()); foreach (v.a[i]) begin if (i % 2) begin od += v.a[i]; cnt[v.a[i]]++; if (v.a[i] == 0 || v.a[i] == 15) ext++; end else ev += v.a[i]; end end
      if (ev != n * 160 || od != n * 340) bad++;
      for (int k = 4; k <= 15; k++) if (cnt[k] == 0) bad++;                               // 홀수 자리(평균 10.6)는 4~15가 모두 나온다
      if (ext > n * 32 / 2) bad++; end                                                    // 끝 값이 절반을 넘지 않는다
    $display("even places fixed, odd places spread %s", bad ? "FAIL" : "PASS");
  end
endmodule
