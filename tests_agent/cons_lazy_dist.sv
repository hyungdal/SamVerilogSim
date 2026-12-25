// 확인을 미루는 값 고르기의 분포: 전파로 본 범위 안에서 뽑아도 값은 고르게 나와야 한다(범위 밖의 헛된 후보만 줄어든다).
// 큰 사슬에서 한 원소만 남기고 나머지를 상태 값으로 고정해, 남은 원소가 이웃 사이의 값을 고르게 갖는지 센다. 빈도는 넉넉한 범위로 본다(기대 50에 20~90).
class Gap #(int N = 24, int W = 64);
  rand bit [W-1:0] a[N]; bit [W-1:0] val[N]; int free;
  constraint c { foreach (a[i]) { if (i > 0) a[i] >= a[i-1]; if (i != free) a[i] == val[i]; } }
endclass

class SGap #(int N = 40);      // 부호 있는 원소
  rand int a[N]; int val[N]; int free;
  constraint c { foreach (a[i]) { if (i > 0) a[i] >= a[i-1]; if (i != free) a[i] == val[i]; } }
endclass

class Two #(int N = 60);       // 이웃한 두 원소가 남는다: (x, y), lo <= x <= y <= hi. 열 가지 쌍이 다 나온다
  rand int a[N]; int val[N]; int free;
  constraint c { foreach (a[i]) { if (i > 0) a[i] >= a[i-1]; if (i != free && i != free + 1) a[i] == val[i]; } }
endclass

module top;
  function automatic int spread(int cnt[], int lo, int hi);   // 모든 칸이 [lo, hi] 안이면 1
    foreach (cnt[i]) if (cnt[i] < lo || cnt[i] > hi) return 0;
    return 1;
  endfunction
  initial begin
    Gap #(24, 64) g; Gap #(40, 32) h; SGap #(40) s; Two #(60) t; int bad, cnt[], pairs[int];
    // 64비트: 이웃이 base와 base + 15. 맨 위 비트를 넘나드는 자리에서도 같다
    g = new; g.free = 11;
    begin bit [63:0] bases[3] = '{64'd1000, 64'h7fff_ffff_ffff_fff8, 64'hffff_ffff_ffff_fff0};
      foreach (bases[b]) begin
        foreach (g.val[i]) g.val[i] = i < 11 ? bases[b] : bases[b] + 15;
        bad = 0; cnt = new[16];
        repeat (800) begin
          if (!g.randomize()) bad++;
          if (g.a[11] < bases[b] || g.a[11] > bases[b] + 15) bad++; else cnt[int'(g.a[11] - bases[b])]++;
        end
        $display("w64 %0d: bad=%0d even=%0d", b, bad, spread(cnt, 20, 90));
      end
    end
    // 32비트: 범위가 2의 거듭제곱에 꼭 맞는 경우(0x100..0x10f)와 어긋난 경우(250..265)
    h = new; h.free = 20;
    begin int unsigned bases[2] = '{32'h100, 32'd250};
      foreach (bases[b]) begin
        foreach (h.val[i]) h.val[i] = i < 20 ? bases[b] : bases[b] + 15;
        bad = 0; cnt = new[16];
        repeat (800) begin
          if (!h.randomize()) bad++;
          if (h.a[20] < bases[b] || h.a[20] > bases[b] + 15) bad++; else cnt[h.a[20] - bases[b]]++;
        end
        $display("w32 %0d: bad=%0d even=%0d", b, bad, spread(cnt, 20, 90));
      end
    end
    // 부호 있는 값: -8..7
    s = new; s.free = 17; bad = 0; cnt = new[16];
    foreach (s.val[i]) s.val[i] = i < 17 ? -8 : 7;
    repeat (800) begin
      if (!s.randomize()) bad++;
      if (s.a[17] < -8 || s.a[17] > 7) bad++; else cnt[s.a[17] + 8]++;
    end
    $display("signed: bad=%0d even=%0d", bad, spread(cnt, 20, 90));
    // 남는 원소가 맨 앞이나 맨 뒤여도 같다(한쪽 이웃만 있다: 다른 쪽은 형의 끝)
    bad = 0; cnt = new[16]; s.free = 0;
    foreach (s.val[i]) s.val[i] = -32'sh7fff_fff1;        // a[0]은 가장 작은 값부터 16개
    repeat (800) begin
      if (!s.randomize()) bad++;
      if (s.a[0] > -32'sh7fff_fff1) bad++; else cnt[s.a[0] + 32'sh7fff_ffff + 1]++;
    end
    $display("first: bad=%0d even=%0d", bad, spread(cnt, 20, 90));
    // 두 원소: 0 <= x <= y <= 3 인 열 쌍이 모두 나오고 다른 쌍은 없다
    t = new; t.free = 30; bad = 0;
    foreach (t.val[i]) t.val[i] = i < 30 ? 0 : 3;
    repeat (400) begin
      if (!t.randomize()) bad++;
      if (t.a[30] < 0 || t.a[31] > 3 || t.a[30] > t.a[31]) bad++; else pairs[t.a[30] * 4 + t.a[31]]++;
    end
    $display("two: bad=%0d pairs=%0d", bad, pairs.num());
  end
endmodule
