// 매개변수 클래스의 속성을 밖에서 읽고 쓰기: 경계.
// 첫 속성과 마지막 속성, 속성이 하나뿐인 클래스, 속성이 많은 클래스, 형 매개변수, localparam,
// 정적 속성 사이에 낀 속성, 크기가 변하는 속성(문자열, 큐, 동적 배열, 연관 배열).
class One #(int K = 0); int only; function int get; return only; endfunction endclass
class Many #(int K = 3);
  int p0, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19;
  function int sum; return p0 + p1 + p2 + p3 + p4 + p5 + p6 + p7 + p8 + p9 + p10 + p11 + p12 + p13 + p14 + p15 + p16 + p17 + p18 + p19; endfunction
  function int at(int i);
    case (i) 0: return p0; 1: return p1; 9: return p9; 10: return p10; 18: return p18; 19: return p19; default: return -1; endcase
  endfunction
endclass
class Ty #(type T = int, int N = 2);
  localparam int M = N * 2;
  T first;
  static int made = 0;      // 정적 속성은 객체 안에 자리가 없다
  T mid[N];
  static T shared;
  T last;
  function new; made++; endfunction
  function string show; string s = $sformatf("%0d", first); foreach (mid[i]) s = {s, $sformatf(" %0d", mid[i])}; return {s, $sformatf(" %0d", last)}; endfunction
endclass
class Dyn #(int K = 1);
  string s;
  int q[$];
  byte d[];
  int aa[string];
  int tail;
  function string show; return $sformatf("%s|%p|%p|%0d|%0d", s, q, d, aa.num(), tail); endfunction
endclass
module t;
  int fails = 0;
  task automatic chk(string what, string got, string want);
    if (got != want) begin fails++; $display("FAIL %s: got '%s' want '%s'", what, got, want); end
    else $display("ok   %s: %s", what, got);
  endtask
  One #(5) o = new;
  Many #(1) m = new;
  Ty #(byte, 3) tb;   // initial에서 만든다(정적 속성의 초기화와 선언 초기화의 순서는 정해져 있지 않다)
  Ty #(shortint) ts = new;
  Ty #(.N(1)) ti = new;
  Dyn #(2) dy = new;
  initial begin
    o.only = 11; chk("one", $sformatf("%0d %0d", o.only, o.get()), "11 11");
    // 마지막, 첫, 가운데 속성
    m.p19 = 1900; chk("many last", $sformatf("%0d %0d %0d", m.sum(), m.at(19), m.at(18)), "1900 1900 0");
    m.p0 = 1; chk("many first", $sformatf("%0d %0d %0d", m.sum(), m.at(0), m.at(1)), "1901 1 0");
    m.p10 = 100; m.p9 = 90; chk("many mid", $sformatf("%0d %0d %0d", m.sum(), m.at(9), m.at(10)), "2091 90 100");
    chk("many read", $sformatf("%0d %0d %0d %0d %0d", m.p0, m.p9, m.p10, m.p18, m.p19), "1 90 100 0 1900");
    // 형 매개변수와 정적 속성
    tb = new;
    tb.last = -2; tb.first = 100; tb.mid[2] = 7;
    chk("ty byte", tb.show(), "100 0 0 7 -2");
    tb.first = 200;   // byte로 잘린다
    chk("ty byte wrap", $sformatf("%0d %0d", tb.first, $bits(tb.last)), "-56 8");
    ts.last = 16'h7fff; ts.mid[1] = -1;
    chk("ty shortint", ts.show(), "0 0 -1 32767");
    ti.mid[0] = 5; ti.last = 6;
    chk("ty int", ti.show(), "0 5 6");
    Ty #(byte, 3)::shared = 9; Ty #(shortint)::shared = 300;
    chk("static", $sformatf("%0d %0d %0d %0d %0d", tb.shared, ts.shared, ti.shared, tb.made, Ty #(byte, 3)::M), "9 300 0 1 6");
    chk("ty byte kept", tb.show(), "-56 0 0 7 -2");
    // 크기가 변하는 속성
    dy.tail = 3; chk("dyn tail", dy.show(), "|'{}|'{}|0|3");
    dy.q.push_back(4); dy.q.push_front(2); dy.s = "hey"; dy.d = new[2]; dy.d[1] = 8; dy.aa["k"] = 1;
    chk("dyn all", dy.show(), "hey|'{2, 4}|'{0, 8}|1|3");
    chk("dyn read", $sformatf("%0d %0d %0d %s %0d", dy.q.size(), dy.d.size(), dy.aa["k"], dy.s.toupper(), dy.tail), "2 2 1 HEY 3");
    if (fails == 0) $display("PASS"); else $display("FAILED %0d", fails);
  end
endmodule
