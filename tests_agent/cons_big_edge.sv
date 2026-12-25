// 큰 배열 제약의 경계: 해가 하나뿐인 사슬, 원소 수가 아주 적거나 묶음을 나누는 문턱 근처인 배열, 넓은 원소, 부호 있는 원소, 난수 크기.
class Tight #(int N = 256);   // 8비트 256개가 엄격히 올라가면 a[i] == i뿐이다
  rand bit [7:0] a[N];
  constraint up { foreach (a[i]) if (i > 0) a[i] > a[i-1]; }
  function bit ok(); foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) return 0; return 1; endfunction
endclass

class Wide;                   // 100비트 원소의 사슬
  rand bit [99:0] a[120];
  constraint up { foreach (a[i]) if (i > 0) a[i] > a[i-1]; a[119] < 100'd500; }
  function bit ok(); foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) return 0; return a[119] < 500; endfunction
endclass

class Sgn;                    // 부호 있는 원소: 음수에서 양수로 넘어간다
  rand shortint a[300];
  constraint up { foreach (a[i]) if (i > 0) a[i] > a[i-1]; a[0] == -150; a[299] == 149; }
  function bit ok(); foreach (a[i]) if (a[i] != i - 150) return 0; return 1; endfunction
endclass

class Sz;                     // 크기도 난수다
  rand bit [9:0] q[$];
  constraint c { q.size() inside {[150:250]}; foreach (q[i]) if (i > 0) q[i] > q[i-1]; }
  function bit ok();
    if (q.size() < 150 || q.size() > 250) return 0;
    foreach (q[i]) if (i > 0 && q[i] <= q[i-1]) return 0;
    return 1;
  endfunction
endclass

class Small;                  // 원소 수를 바꿔 가며: 0, 1, 2개와 묶음을 나누는 문턱 앞뒤
  rand bit [5:0] a[];
  constraint up { foreach (a[i]) if (i > 0) a[i] > a[i-1]; }
  function bit ok(); foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) return 0; return 1; endfunction
endclass

module top;
  initial begin
    Tight #(256) t; Tight #(257) t2; Wide w; Sgn s; Sz z; Small m; int bad;
    t = new; bad = 0;
    repeat (3) begin if (!t.randomize() || !t.ok()) bad++; foreach (t.a[i]) if (t.a[i] != i) bad++; end
    t2 = new; if (t2.randomize()) bad++;     // 257개는 들어갈 수 없다
    $display("tight %s", bad == 0 ? "PASS" : "FAIL");
    w = new; bad = 0; repeat (3) if (!w.randomize() || !w.ok()) bad++;
    $display("wide %s", bad == 0 ? "PASS" : "FAIL");
    s = new; bad = 0; repeat (3) if (!s.randomize() || !s.ok()) bad++;
    $display("signed %s", bad == 0 ? "PASS" : "FAIL");
    z = new; bad = 0; repeat (5) if (!z.randomize() || !z.ok()) bad++;
    $display("random size %s", bad == 0 ? "PASS" : "FAIL");
    m = new; bad = 0;
    for (int n = 0; n <= 64; n++) begin
      m.a = new[n];
      repeat (2) if (!m.randomize() || m.a.size() != n || !m.ok()) bad++;
      if (n == 64) foreach (m.a[i]) if (m.a[i] != i) bad++;
    end
    m.a = new[65]; if (m.randomize()) bad++;
    $display("small sizes %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
