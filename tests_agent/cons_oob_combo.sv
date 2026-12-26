// 범위 밖 읽기와 다른 기능의 조합: 다차원 배열, 인덱스 식 안의 범위 밖 읽기, with 절, inside, dist, 객체의 배열,
// randomize() with, std::randomize(), 함수 호출(함수 몸 안에서 읽은 범위 밖 값은 그 함수의 결과일 뿐이라 x가 아니다).
class Inner; int t[2] = '{3, 4}; rand int ra[2]; endclass
class C; rand int a[4]; rand int m[2][3]; rand int y; int s[3] = '{0, 1, 2}; int big[4] = '{9, 9, 9, 9}; int k = 3; Inner in = new;
  function int peek(int i); return s[i]; endfunction               // peek(3)은 0이다 (7.4.6)
  function int total(); int r = 0; for (int i = 0; i <= 3; i++) r += s[i]; return r; endfunction
  constraint c_2d_in  { m[1][3] == 0; }
  constraint c_2d_out { y == m[2][0]; }
  constraint c_2d_ok  { y == m[1][2]; m[1][2] == 12; }
  constraint c_nest   { a[s[k]] == 5; }                              // 인덱스 식이 범위 밖을 읽는다
  constraint c_nest_ok { a[s[k - 1]] == 5; }
  constraint c_with   { a.sum() with (item.index < 4 ? s[item.index] : 0) == y; }   // s[3]을 읽는다
  constraint c_with_ok { a.sum() with (item.index < 3 ? s[item.index] : 10) == y; }
  constraint c_inside { y inside {s[0], s[k], 50}; }
  constraint c_range  { y inside {[s[1] : s[k]]}; }
  constraint c_dist   { y dist {s[k] := 1, 7 := 1}; }
  constraint c_obj    { y == in.t[2]; }
  constraint c_obj_r  { y == in.ra[2]; }
  constraint c_obj_ok { y == in.t[1]; }
  constraint c_fn     { y == peek(k) + 20; }
  constraint c_fn2    { y == total(); }
  constraint c_fn_arg { y == peek(big[4]); }                         // 인자가 범위 밖을 읽는다
endclass
module t;
  C c = new; int n = 0, bad = 0, v, w[3] = '{1, 2, 3}, i = 3;
  task chk(string name, bit ok); n++; if (!ok) begin bad++; $display("FAIL %s", name); end endtask
  task one(string name, int id, bit want);
    c.constraint_mode(0);
    case (id) 0: c.c_2d_in.constraint_mode(1); 1: c.c_2d_out.constraint_mode(1); 2: c.c_2d_ok.constraint_mode(1); 3: c.c_nest.constraint_mode(1); 4: c.c_nest_ok.constraint_mode(1);
      5: c.c_with.constraint_mode(1); 6: c.c_with_ok.constraint_mode(1); 7: c.c_inside.constraint_mode(1); 8: c.c_range.constraint_mode(1); 9: c.c_dist.constraint_mode(1);
      10: c.c_obj.constraint_mode(1); 11: c.c_obj_r.constraint_mode(1); 12: c.c_obj_ok.constraint_mode(1); 13: c.c_fn.constraint_mode(1); 14: c.c_fn2.constraint_mode(1); 15: c.c_fn_arg.constraint_mode(1); endcase
    chk(name, c.randomize() == want);
  endtask
  initial begin
    one("2d inner index", 0, 0); one("2d outer index", 1, 0); one("2d in range", 2, 1); chk("2d value", c.y == 12);
    one("index reads out of range", 3, 0); one("index in range", 4, 1); chk("nested value", c.a[2] == 5);
    one("with clause", 5, 0); one("with clause guarded", 6, 1); chk("with value", c.y == 13);
    one("inside list", 7, 1); chk("inside skips the missing value", c.y inside {0, 50});   // 범위 밖을 읽은 값은 ==?에서도 무엇과도 맞지 않는다. 목록의 나머지 값으로 풀린다
    one("inside range", 8, 0); one("dist", 9, 1); chk("dist skips the missing value", c.y == 7);
    c.k = 2; one("inside list in range", 7, 1); chk("inside value", c.y inside {0, 2, 50}); one("inside range in range", 8, 1); chk("range value", c.y inside {1, 2}); one("dist in range", 9, 1); chk("dist value", c.y inside {2, 7}); c.k = 3;
    one("array of another object", 10, 0); one("rand array of another object", 11, 0); one("object in range", 12, 1); chk("object value", c.y == 4);
    one("read inside a function", 13, 1); chk("function value", c.y == 20);
    one("loop inside a function", 14, 1); chk("loop value", c.y == 3);
    one("argument reads out of range", 15, 0);
    // randomize() with와 std::randomize()
    c.constraint_mode(0);
    chk("with block", !c.randomize() with { y == a[4]; });
    chk("with block local array", !c.randomize() with { y == w[i]; });
    chk("with block in range", c.randomize() with { y == w[i - 1]; } && c.y == 3);
    chk("std::randomize", !std::randomize(v) with { v == w[i]; });
    chk("std::randomize guarded", std::randomize(v) with { i < 3 -> v == w[i]; v inside {[1:3]}; } && v inside {[1:3]});
    i = 0; chk("std::randomize in range", std::randomize(v) with { i < 3 -> v == w[i]; } && v == 1);
    $display("%0d checks, %0d bad", n, bad);
    if (!bad) $display("PASS");
  end
endmodule
