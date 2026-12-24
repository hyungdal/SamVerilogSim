// union, tagged union, 패턴 매칭 (7.3, 11.9, 12.6)
module top;
  typedef union tagged { void Invalid; int Valid; } vint;
  typedef union tagged {
    struct { bit [4:0] r1, r2, rd; } Add;
    union tagged { bit [9:0] JmpU; struct { bit [1:0] cc; bit [9:0] addr; } JmpC; } Jmp;
  } instr;
  typedef union tagged packed { bit [6:0] v1; logic [3:0] v2; void none; } pk;
  typedef union { bit [7:0] b; bit [3:0] n; struct { bit [3:0] x; int y; } s; } raw;
  typedef struct { int a; string s; logic [3:0] m; } rec;
  vint a, b; instr i; pk p; raw u, u2; rec r; vint arr[3]; int cnt = 0; logic [3:0] lv;

  function automatic string show(vint v);
    case (v) matches
      tagged Invalid: return "invalid";
      tagged Valid .n &&& (n > 100): return $sformatf("big %0d", n);
      tagged Valid 7: return "seven";
      tagged Valid .n: return $sformatf("valid %0d", n);
    endcase
  endfunction
  function automatic int depth(vint v);   // 재귀 안에서도 패턴 변수는 따로다
    if (v matches tagged Valid .n &&& n > 0) begin int d; vint w; w = tagged Valid (n - 1); d = depth(w); return d + n; end
    else return 0;
  endfunction
  function vint next(vint v); cnt++; if (v matches tagged Valid .n) return tagged Valid (n + 1); return tagged Valid 0; endfunction

  always @(u.n) $display("u.n -> %0d", u.n);
  initial begin
    $display("%s %p", show(a), a); a = tagged Valid 7; $display("%s", show(a)); a = tagged Valid (123); $display("%s %p %0d", show(a), a, a.Valid);
    a.Valid = 5; a.Valid[1:0] = 2; $display("%s depth %0d", show(a), depth(a)); b = a; $display("%b %b", a == b, a != b); b = tagged Invalid; $display("%b", a == b);
    i = tagged Add '{5'd1, 5'd2, 5'd3};
    repeat (3) begin
      case (i) matches
        tagged Add '{.x, .y, .z}: begin $display("add %0d %0d %0d", x, y, z); i = tagged Jmp (tagged JmpC '{2'd2, 10'h155}); $display("still %0d", x); end
        tagged Jmp (tagged JmpU .t): $display("jmpu %h", t);
        tagged Jmp (tagged JmpC '{cc: .c, addr: .*}): begin $display("jmpc %0d %h", c, i.Jmp.JmpC.addr); i = tagged Jmp (tagged JmpU 10'h3ff); end
      endcase
    end
    p = tagged v1 (85); $display("%b %p %0d", p, p, p.v1); p.v1[0] = 0; $display("%b", p); p = tagged v2 4'b10x1; $display("%b %p", p, p); p = tagged none; $display("%b %p %0d", p[8:7], p, $bits(p));
    p = tagged v2 4'b1z01;
    casez (p) matches tagged v2 4'b1101: $display("casez"); default: $display("no"); endcase
    case (p) matches tagged v2 4'b1101: $display("case"); tagged v2 4'b1z01: $display("exact"); endcase
    casex (4'bx011) matches 4'b10z1: $display("casex"); default: $display("no"); endcase
    r = '{3, "abc", 4'b1x00}; if (r matches '{s: "abc", a: .q, m: 4'b1x00}) $display("rec %0d", q); else $display("no");
    if (r matches '{3, .str, .mm} &&& a matches tagged Valid .vv &&& vv == 6) $display("%s %b %0d", str, mm, vv); else $display("no");
    lv = a matches tagged Valid .n ? n + 1 : 0; $display("%0d %b", lv, a matches tagged Invalid);
    lv = next(a) matches tagged Valid .n ? n + n : 0; $display("%0d calls %0d", lv, cnt);
    arr[1] = tagged Valid 9; foreach (arr[k]) if (arr[k] matches tagged Valid .n) $display("arr[%0d]=%0d", k, n); else $display("arr[%0d] none", k);
    u.b = 8'h8c; #1 $display("%0d %0d %p", u.b, u.n, u); u.n = 4'h5; #1 $display("%0d %p", u.b, u); u.s = '{4'd9, 77}; #1 $display("%0d %0d %0d", u.n, u.s.x, u.s.y); u2 = u; u2.s.y = 78; $display("%0d %0d %b", u.s.y, u2.s.y, u2.n == u.n);
    u.b <= 8'h33; $display("%0d", u.b); #1 $display("%h", u.b);
  end
endmodule
