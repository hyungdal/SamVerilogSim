// 큰 배열의 제약: 원소를 굳힐 때마다 묶음이 갈라지는 사슬, 갈라지지 않는 unique, 한 변수의 비트가 서로 다른 사슬에 든 경우.
// 값이 아니라 제약을 지키는지만 본다(난수열에 기대지 않는다).
class Chain;
  rand int unsigned a[];
  constraint c { foreach (a[i]) { a[i] < 1000; if (i > 0) a[i] >= a[i-1]; } }
  function new(int n); a = new[n]; endfunction
  function bit ok();
    foreach (a[i]) if (a[i] >= 1000 || (i > 0 && a[i] < a[i-1])) return 0;
    return 1;
  endfunction
endclass

// 아래 4비트와 위 4비트가 서로 다른 사슬이다. 한 원소의 두 토막은 절로 이어져 있지 않다
class Nib;
  rand bit [7:0] a[60];
  constraint lo { foreach (a[i]) if (i > 0) a[i][3:0] >= a[i-1][3:0]; }
  constraint hi { foreach (a[i]) if (i > 0) a[i][7:4] != a[i-1][7:4]; }
  function bit ok();
    foreach (a[i]) if (i > 0 && (a[i][3:0] < a[i-1][3:0] || a[i][7:4] == a[i-1][7:4])) return 0;
    return 1;
  endfunction
endclass

// 두 배열이 원소마다 이어져 있고 한쪽만 사슬이다. 엄격한 순서라 값이 빠듯하다
class Pair;
  rand bit [7:0] a[80], b[80];
  constraint c { foreach (a[i]) { a[i] + b[i] == 8'd200; if (i > 0) b[i] > b[i-1]; } }
  function bit ok();
    foreach (a[i]) if (a[i] + b[i] != 8'd200 || (i > 0 && b[i] <= b[i-1])) return 0;
    return 1;
  endfunction
endclass

// 모든 원소가 서로 이어져 있다(갈라지지 않는다). 값의 가짓수와 원소 수가 같아 순열만 해다
class Perm;
  rand bit [4:0] a[32];
  constraint c { unique {a}; }
  function bit ok();
    bit seen[32];
    foreach (a[i]) begin if (seen[a[i]]) return 0; seen[a[i]] = 1; end
    return 1;
  endfunction
endclass

// 사슬 가운데가 상태 값으로 묶여 있고, 풀 수 없는 경우도 본다
class Pin;
  rand bit [9:0] a[200];
  int lim;
  constraint c { foreach (a[i]) if (i > 0) a[i] > a[i-1]; a[100] == lim; }
  function bit ok();
    foreach (a[i]) if (i > 0 && a[i] <= a[i-1]) return 0;
    return a[100] == lim;
  endfunction
endclass

// x끼리는 XOR로만 이어져 있고(세 리터럴짜리 절뿐이다) y는 0..15가 차례로 나와야 한다. x[0]을 정하면 나머지가 정해진다
class Xr;
  rand bit [3:0] x[17], y[16];
  constraint c { foreach (y[i]) { y[i] == (x[i] ^ x[i+1]); if (i > 0) y[i] > y[i-1]; } }
  function bit ok();
    foreach (y[i]) if (y[i] != i || y[i] != (x[i] ^ x[i+1])) return 0;
    return 1;
  endfunction
endclass

module top;
  initial begin
    Chain ch; Nib nb; Pair pr; Perm pm; Pin pn; Xr xr; int bad, spread;
    ch = new(600); bad = 0; spread = 0;
    repeat (3) begin
      if (!ch.randomize() || !ch.ok()) bad++;
      if (ch.a[599] != ch.a[0]) spread++;
    end
    $display("chain %s", bad == 0 && spread == 3 ? "PASS" : "FAIL");
    nb = new; bad = 0; repeat (20) if (!nb.randomize() || !nb.ok()) bad++;
    $display("nibble %s", bad == 0 ? "PASS" : "FAIL");
    pr = new; bad = 0; repeat (10) if (!pr.randomize() || !pr.ok()) bad++;
    $display("pair %s", bad == 0 ? "PASS" : "FAIL");
    pm = new; bad = 0; repeat (20) if (!pm.randomize() || !pm.ok()) bad++;
    $display("perm %s", bad == 0 ? "PASS" : "FAIL");
    xr = new; bad = 0; repeat (40) if (!xr.randomize() || !xr.ok()) bad++;
    $display("xor %s", bad == 0 ? "PASS" : "FAIL");
    pn = new; bad = 0;
    pn.lim = 100; if (!pn.randomize() || !pn.ok() || pn.a[0] != 0) bad++;       // a[0..100]은 0..100뿐이다
    pn.lim = 924; if (!pn.randomize() || !pn.ok() || pn.a[199] != 1023) bad++;  // a[100..199]는 924..1023뿐이다
    pn.lim = 500; repeat (5) if (!pn.randomize() || !pn.ok()) bad++;
    pn.lim = 99; if (pn.randomize(null)) bad++;                                 // 앞의 100개가 들어갈 자리가 없다
    $display("pin %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
