// 엄격한 사슬의 자리 세기의 경계값: 값의 수와 원소 수가 꼭 같은 범위(해가 하나), 하나 남는 범위, 형의 가장 작은 값·큰 값에 붙은 범위, 8비트를 다 쓰는 256개, 64비트의 끝, 64비트보다 넓은 원소.
class Fit #(int N = 400);     // [base : base + N - 1 + spare]
  rand int a[N]; int base, spare;
  constraint c { foreach (a[i]) { a[i] >= base; a[i] <= base + N - 1 + spare; if (i > 0) a[i] > a[i-1]; } }
  function int bad(); int n = 0, skip = 0;
    foreach (a[i]) begin if (a[i] < base || a[i] > base + N - 1 + spare) n++; if (i > 0 && a[i] <= a[i-1]) n++; if (a[i] != base + i) skip++; end
    if (spare == 0 && skip != 0) n++;
    return n; endfunction
endclass

class UFit #(int N = 300);    // 부호 없는 32비트의 양 끝
  rand bit [31:0] a[N]; bit top;
  constraint c { foreach (a[i]) { if (top) a[i] >= 32'hffff_ffff - (N - 1); else a[i] < N; if (i > 0) a[i] > a[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) if (a[i] != (top ? 32'hffff_ffff - (N - 1) + i : i)) n++; return n; endfunction
endclass

class Bytes;                  // 8비트 값 256개를 다 쓴다
  rand bit [7:0] a[256]; rand byte s[256];
  constraint c { foreach (a[i]) if (i > 0) { a[i] > a[i-1]; s[i] < s[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] != i) n++; if (s[i] != 127 - i) n++; end return n; endfunction
endclass

class W64 #(int N = 300);     // 64비트의 가장 큰 값에 붙은 꼭 맞는 사슬과 부호 있는 64비트의 가장 작은 값
  rand bit [63:0] a[N]; rand longint s[N];
  constraint c { foreach (a[i]) { a[i] >= 64'hffff_ffff_ffff_ffff - (N - 1); s[i] <= 64'sh8000_0000_0000_0000 + (N - 1); if (i > 0) { a[i] > a[i-1]; s[i] > s[i-1]; } } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] != 64'hffff_ffff_ffff_ffff - (N - 1) + i) n++; if (s[i] != 64'sh8000_0000_0000_0000 + i) n++; end return n; endfunction
endclass

class W100 #(int N = 150);    // 64비트보다 넓은 원소(자리를 세지 않는 길)
  rand bit [99:0] a[N];
  constraint c { foreach (a[i]) { a[i] >= 100'd1 << 70; a[i] < (100'd1 << 70) + 100'd400; if (i > 0) a[i] > a[i-1]; } }
  function int bad(); int n = 0; foreach (a[i]) begin if (a[i] < 100'd1 << 70 || a[i] >= (100'd1 << 70) + 100'd400) n++; if (i > 0 && a[i] <= a[i-1]) n++; end return n; endfunction
endclass

module top;
  initial begin
    Fit #(400) f; UFit #(300) u; Bytes b; W64 #(300) w; W100 #(150) x; int bad;
    f = new; bad = 0;
    begin int bs[4] = '{0, -32'sh8000_0000, 32'sh7fff_ffff - 399, -200}; foreach (bs[j]) begin f.base = bs[j]; f.spare = 0; repeat (2) begin if (!f.randomize()) bad++; bad += f.bad(); end end end
    $display("fit: bad=%0d", bad);
    bad = 0;
    begin int bs[3] = '{0, -32'sh8000_0000, 32'sh7fff_ffff - 400}; foreach (bs[j]) begin f.base = bs[j]; f.spare = 1; repeat (4) begin if (!f.randomize()) bad++; bad += f.bad(); end end end
    f.base = -7; f.spare = 3; repeat (4) begin if (!f.randomize()) bad++; bad += f.bad(); end
    $display("spare: bad=%0d", bad);
    u = new; bad = 0;
    repeat (2) begin u.top = 0; if (!u.randomize()) bad++; bad += u.bad(); u.top = 1; if (!u.randomize()) bad++; bad += u.bad(); end
    $display("ufit: bad=%0d", bad);
    b = new; bad = 0;
    repeat (3) begin if (!b.randomize()) bad++; bad += b.bad(); end
    $display("bytes: bad=%0d", bad);
    w = new; bad = 0;
    repeat (2) begin if (!w.randomize()) bad++; bad += w.bad(); end
    $display("w64: bad=%0d", bad);
    x = new; bad = 0;
    repeat (3) begin if (!x.randomize()) bad++; bad += x.bad(); end
    $display("w100: bad=%0d", bad);
  end
endmodule
