// randsequence (18.17). 무작위 결과는 허용되는 집합에 드는지만 본다
module top;
  int x, n1, n2, cnt[string]; string s; bit ok; int depth;
  function automatic int calc(int lim);   // 함수 안, 바깥 지역 변수
    int acc = 0;
    randsequence (main)
      main : repeat (lim) step done;
      step : { acc += 2; };
      done : { acc *= 10; };
    endsequence
    return acc;
  endfunction
  function int early();
    for (int i = 0; i < 5; i++) begin
      randsequence () a : b c b; b : { if (i == 3) break; x++; for (int k = 0; k < 10; k++) if (k == 2) break; }; c : { if (i == 1) return; x += 10; } { x += 100; }; endsequence
    end
    return x;
  endfunction
  task automatic rec();   // 재귀와 시간 경과
    randsequence (e)
      e : t | t plus e := 1;
      t : { s = {s, "1"}; #1; };
      plus : { s = {s, "+"}; #1; };
    endsequence
  endtask
  task automatic down(int k);
    randsequence (m)
      m : go(k);
      void go(int d, int by = 1) : if (d > 0) more(d, by) else stop;
      more(int d, int by) : { depth++; } go(d - by, .by(by));
      stop : { $display("stop at %0d", depth); };
    endsequence
  endtask
  task order(real deg);
    s = "";
    case (deg)
      0.0: randsequence (t) t : rand join (0.0) s1 s2; s1 : a b; s2 : c d; a : { s = {s, "A"}; }; b : { s = {s, "B"}; }; c : { s = {s, "C"}; }; d : { s = {s, "D"}; }; endsequence
      1.0: randsequence (t) t : rand join (1.0) s1 s2; s1 : a b; s2 : c d; a : { s = {s, "A"}; }; b : { s = {s, "B"}; }; c : { s = {s, "C"}; }; d : { s = {s, "D"}; }; endsequence
      default: randsequence (t) t : rand join s1 s2; s1 : a b; s2 : c d; a : { s = {s, "A"}; }; b : { s = {s, "B"}; }; c : { s = {s, "C"}; }; d : { s = {s, "D"}; }; endsequence
    endcase
  endtask
  initial begin
    $display("%0d", calc(4)); $display("%0d", early());
    // 가중치: 0이면 고르지 않는다. 비율은 넉넉한 범위로 본다
    repeat (1000) randsequence (m) m : p := 3 | q := 1 | r := 0; p : { n1++; }; q : { n2++; }; r : { $display("never"); }; endsequence
    $display("%0d %b", n1 + n2, n1 > 650 && n1 < 850);
    n1 = 0; repeat (200) randsequence (m) m : p := (n1 < 5) | q := (n1 >= 5); p : { n1++; }; q : ; endsequence $display("%0d", n1);
    // 반환값: 여러 번 나오면 1부터 시작하는 배열
    randsequence (bin_op)
      void bin_op : value operator value { $display("%s %b %b", operator, value[1], value[2]); ok = value[1] == 8'd1 && value[2] == 8'd2; };
      bit [7:0] value : { x = ok ? 9 : n2 > 0 ? 1 : 2; n2 = 0; return x; };
      string operator : add := 1 { return "+"; } | dec := 0 { return "-"; };
      add : { $display("add"); }; dec : { $display("dec"); };
    endsequence
    $display("%b", ok);
    s = ""; rec(); for (int i = 0; i < s.len(); i++) if (s[i] != (i % 2 ? "+" : "1")) $display("bad %s", s); $display("%b", $time == s.len() && s.len() % 2 == 1);
    down(5); down(3);
    foreach (cnt[k]) $display("no");
    repeat (400) begin order(0.0); cnt[s]++; end foreach (cnt[k]) $display("0.0 %s %b", k, cnt[k] > 50); cnt.delete();
    repeat (400) begin order(1.0); cnt[s]++; end foreach (cnt[k]) $display("1.0 %s %b", k, cnt[k] > 20); cnt.delete();
    repeat (600) begin order(0.5); cnt[s]++; end foreach (cnt[k]) $display("0.5 %s %b", k, cnt[k] > 20); cnt.delete();
    // case, 이름 붙은 블록을 밖에서 끝내기, fork
    for (int i = 0; i < 4; i++) randsequence (m) m : case (i & 3) 0: z; 1, 2: o(i); default: d; endcase; z : { $write("z "); }; void o(int v) : { $write("o%0d ", v); }; d : { $display("d"); }; endsequence
    fork
      begin : blk randsequence (m) m : t m; t : { x = $time; #3; }; endsequence $display("no"); end
      begin #10 disable blk; #1 $display("disabled %b", $time - x > 0); end
    join
    randsequence (m) m : f f; f : { automatic int v = x; x++; fork begin #1 $display("fork %0d", v - x); end join_none }; endsequence
    #2;
    begin : named randsequence (m) m : { disable named; }; endsequence $display("no"); end
    $display("end");
  end
endmodule
