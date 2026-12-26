// 실패와 경고, 그리고 4-state 배열과의 일치: 같은 제약을 int 배열과 logic 배열에 걸면 randomize()의 결과가 같아야 한다
// (범위 밖은 어느 쪽이든 x다). 실패의 경고 문구, x인 인덱스, soft, 비트 선택과의 조합, ==?와 inside도 본다(범위 밖을 읽은 값은 x여도 ==?에서 무엇과도 맞지 않는다).
class P #(type T = int); T a[4] = '{1, 2, 3, 4}; rand T ra[3]; rand int y; rand bit g; int k = 4; logic [3:0] xk = 4'bx;
  constraint c0 { y == a[k]; }
  constraint c1 { y != a[k]; }
  constraint c2 { !(y == a[k]); }
  constraint c3 { a[k] == a[k]; }
  constraint c4 { y == ra[3]; }
  constraint c5 { ra[0] + ra[3] == 1; }
  constraint c6 { y == a[xk]; }
  constraint c7 { y == a[k][0]; }
  constraint c8 { y == a[k] * 0; }
  constraint c9 { y > 0 || a[k] == 0; }
  constraint c10 { y ==? a[k]; }
  constraint c11 { y inside {a[k]}; }
  constraint c12 { y inside {[a[0] : a[k]]}; }
  constraint c13 { soft y == a[k]; }
  constraint c14 { y == $bits(a[k]); }
  constraint c15 { g ? a[k] == 0 : y == 3; }
  constraint c16 { y == $countones(a[k]); }
  constraint c17 { y == (a[k] | 32'hffffffff); }
  constraint c18 { y inside {7, a[k]}; }
  constraint c19 { y !=? a[k]; }
  function int run(int id);
    constraint_mode(0);
    case (id) 0: c0.constraint_mode(1); 1: c1.constraint_mode(1); 2: c2.constraint_mode(1); 3: c3.constraint_mode(1); 4: c4.constraint_mode(1); 5: c5.constraint_mode(1);
      6: c6.constraint_mode(1); 7: c7.constraint_mode(1); 8: c8.constraint_mode(1); 9: c9.constraint_mode(1); 10: c10.constraint_mode(1); 11: c11.constraint_mode(1);
      12: c12.constraint_mode(1); 13: c13.constraint_mode(1); 14: c14.constraint_mode(1); 15: c15.constraint_mode(1); 16: c16.constraint_mode(1); 17: c17.constraint_mode(1); 18: c18.constraint_mode(1); 19: c19.constraint_mode(1); endcase
    return randomize();
  endfunction
endclass
module t;
  P #(int) p2 = new; P #(logic [31:0]) p4 = new; int n = 0, bad = 0;
  // 기대하는 결과. 1인 것: 조건으로 피할 수 있는 것(9, 15), 버려지는 soft(13), 값을 읽지 않는 $bits(14), 목록의 다른 값으로 풀리는 inside(18)
  int want[20] = '{0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0, 1, 0};
  initial begin
    for (int id = 0; id < 20; id++) begin
      int r2, r4; $display("constraint c%0d", id); r2 = p2.run(id); r4 = p4.run(id); n++;
      if (r2 !== r4 || r2 !== want[id]) begin bad++; $display("FAIL c%0d: int array %0d, logic array %0d, want %0d", id, r2, r4, want[id]); end
      if (id == 9 && !(p2.y > 0 && p4.y > 0)) begin bad++; $display("FAIL c9 value"); end
      if (id == 14 && !(p2.y == 32 && p4.y == 32)) begin bad++; $display("FAIL c14 value"); end
      if (id == 18 && !(p2.y == 7 && p4.y == 7)) begin bad++; $display("FAIL c18 value"); end
      if (id == 15 && !(p2.g == 0 && p2.y == 3 && p4.g == 0 && p4.y == 3)) begin bad++; $display("FAIL c15 value"); end
    end
    // 범위 안으로 돌아오면 둘 다 풀린다
    p2.k = 3; p4.k = 3; n++; if (!(p2.run(0) && p4.run(0) && p2.y == 4 && p4.y == 4)) begin bad++; $display("FAIL in range"); end
    $display("%0d checks, %0d bad", n, bad);
    if (!bad) $display("PASS");
  end
endmodule
