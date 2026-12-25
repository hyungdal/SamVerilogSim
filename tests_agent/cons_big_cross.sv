// 큰 배열에서 묶음을 나눈 뒤에도 묶음 사이의 제약이 지켜지는가: 먼 원소끼리 잇는 제약, 두 사슬을 잇는 제약, 2차원 배열, 난수 인덱스.
class Ends;   // 사슬의 양 끝과 가운데를 함께 묶는다
  rand bit [11:0] a[400];
  constraint up { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint far { a[399] - a[0] == 12'd400; a[200] == a[0] + 12'd200; a[0] inside {[100:3000]}; }
  function bit ok();
    foreach (a[i]) if (i > 0 && a[i] < a[i-1]) return 0;
    return a[399] - a[0] == 400 && a[200] == a[0] + 200 && a[0] >= 100 && a[0] <= 3000;
  endfunction
endclass

class Two;    // 두 사슬이 몇 자리에서만 이어진다
  rand bit [9:0] a[200], b[200];
  constraint ca { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint cb { foreach (b[i]) if (i > 0) b[i] <= b[i-1]; }
  constraint link { a[50] == b[150]; a[100] + b[100] == 11'd1000; a[199] < b[0]; }
  function bit ok();
    foreach (a[i]) if (i > 0 && (a[i] < a[i-1] || b[i] > b[i-1])) return 0;
    return a[50] == b[150] && a[100] + b[100] == 1000 && a[199] < b[0];
  endfunction
endclass

class Grid;   // 행마다 사슬이고 열로도 이어진다
  rand bit [7:0] g[12][20];
  constraint row { foreach (g[i, j]) if (j > 0) g[i][j] >= g[i][j-1]; }
  constraint col { foreach (g[i, j]) if (i > 0) g[i][j] > g[i-1][j]; }
  function bit ok();
    foreach (g[i, j]) begin
      if (j > 0 && g[i][j] < g[i][j-1]) return 0;
      if (i > 0 && g[i][j] <= g[i-1][j]) return 0;
    end
    return 1;
  endfunction
endclass

class Idx;    // 난수 인덱스가 사슬의 아무 원소나 가리킨다
  rand bit [9:0] a[150];
  rand int unsigned k;
  constraint up { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint pick { k < 150; a[k] == 10'd512; k inside {[40:110]}; }
  function bit ok();
    foreach (a[i]) if (i > 0 && a[i] < a[i-1]) return 0;
    return k >= 40 && k <= 110 && a[k] == 512;
  endfunction
endclass

class Sums;   // 토막마다 양 끝의 차가 정해져 있고 토막끼리는 사슬로 이어진다
  rand bit [7:0] a[96];
  constraint up { foreach (a[i]) if (i > 0) a[i] >= a[i-1]; }
  constraint s { foreach (a[i]) if (i % 8 == 7) a[i] - a[i-7] == 8'd20; }
  function bit ok();
    foreach (a[i]) begin
      if (i > 0 && a[i] < a[i-1]) return 0;
      if (i % 8 == 7 && a[i] - a[i-7] != 8'd20) return 0;
    end
    return 1;
  endfunction
endclass

module top;
  initial begin
    Ends e; Two t; Grid g; Idx x; Sums s; int bad;
    e = new; bad = 0; repeat (5) if (!e.randomize() || !e.ok()) bad++;
    $display("ends %s", bad == 0 ? "PASS" : "FAIL");
    t = new; bad = 0; repeat (5) if (!t.randomize() || !t.ok()) bad++;
    $display("two chains %s", bad == 0 ? "PASS" : "FAIL");
    g = new; bad = 0; repeat (5) if (!g.randomize() || !g.ok()) bad++;
    $display("grid %s", bad == 0 ? "PASS" : "FAIL");
    x = new; bad = 0; repeat (5) if (!x.randomize() || !x.ok()) bad++;
    $display("random index %s", bad == 0 ? "PASS" : "FAIL");
    s = new; bad = 0; repeat (5) if (!s.randomize() || !s.ok()) bad++;
    $display("block spans %s", bad == 0 ? "PASS" : "FAIL");
  end
endmodule
