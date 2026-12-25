// 제약 풀이기가 아직 풀지 못하는 것: 조용히 무시하지 않고 경고를 낸 뒤 그 제약만 뺀다. 나머지 제약은 지킨다.
// 이 기능들이 구현되면 경고 대신 제약이 지켜지는지 보도록 이 테스트를 바꾼다(HANDOFF.md의 1b~1d).
class U;
  rand bit [7:0] a, b;
  int q[2][$];
  rand bit [1:0] i;
  function int f(int x); return x + 1; endfunction
  constraint c1 { b == f(a); }       // 난수 인자의 함수 호출: 이제 된다(18.5.12, cons_func.sv). 이 줄은 아래 경고의 줄 번호를 지키려고 남겼다
  constraint c2 { q[i[0]].size() == 3; }   // 난수 인덱스로 고른 배열의 size(): 아직 안 된다(원소는 된다: cons_array.sv, 연관 배열은 cons_assoc.sv)
  constraint c3 { a < 10; }
endclass
module t;
  U u = new; int fails = 0;
  initial begin
    u.q[1] = '{1, 2, 3};
    repeat (3) begin if (!u.randomize()) fails++; if (!(u.a < 10) || u.b != u.a + 1) fails++; end
    $display("fails=%0d", fails);
  end
endmodule
