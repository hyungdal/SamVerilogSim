// 매개변수 클래스의 속성을 밖에서 읽고 쓰기: 호출 사이에 상태가 바뀌는 경우.
// 밖에서 쓴 값과 메서드가 쓴 값이 번갈아 보이는지, 객체 둘과 핸들 바꾸기, 얕은 복사, 핸들 배열,
// 논블로킹 대입과 시간이 흐른 뒤의 값, 복합 대입과 증감.
class Acc #(int STEP = 1);
  int lo;
  int hits;
  int hi;
  function void bump; hits++; lo -= STEP; hi += STEP; endfunction
  function string show; return $sformatf("%0d %0d %0d", lo, hits, hi); endfunction
endclass
module t;
  int fails = 0;
  task automatic chk(string what, string got, string want);
    if (got != want) begin fails++; $display("FAIL %s: got '%s' want '%s'", what, got, want); end
    else $display("ok   %s: %s", what, got);
  endtask
  Acc #(10) a = new, b = new, h;
  Acc #(3) arr[4];
  Acc #(3) q[$];
  initial begin
    // 밖에서 쓰고, 메서드가 바꾸고, 다시 밖에서 읽는다
    a.hi = 100; chk("a0", a.show(), "0 0 100");
    a.bump(); chk("a1", $sformatf("%0d %0d %0d", a.lo, a.hits, a.hi), "-10 1 110");
    a.hits = 7; a.bump(); a.lo = 0; a.bump();
    chk("a2", $sformatf("%0d %0d %0d", a.lo, a.hits, a.hi), "-10 9 130");
    // 복합 대입과 증감
    a.hi += 5; a.lo *= 3; a.hits--; ++a.hits; a.hits <<= 1;
    chk("a3", a.show(), "-30 18 135");
    // 두 객체는 섞이지 않는다. 핸들을 바꾸면 다른 객체가 보인다
    b.hits = 1; h = a; h.hi = 1; h = b; h.hi = 2; h.bump();
    chk("a4", a.show(), "-30 18 1");
    chk("b4", b.show(), "-10 2 12");
    // 얕은 복사 뒤에는 따로 바뀐다
    h = new a; h.lo = 99; a.hi = -1;
    chk("copy", {h.show(), " / ", a.show()}, "99 18 1 / -30 18 -1");
    // 핸들 배열과 큐
    foreach (arr[i]) begin arr[i] = new; arr[i].hits = i * 10; arr[i].hi = i; end
    arr[2].bump(); arr[3].lo = arr[2].hi + arr[1].hits;
    chk("arr", $sformatf("%s / %s / %s / %s", arr[0].show(), arr[1].show(), arr[2].show(), arr[3].show()), "0 0 0 / 0 10 1 / -3 21 5 / 15 30 3");
    q.push_back(arr[1]); q.push_back(arr[3]); q[0].hi = 500; q[$].hits += 1;
    chk("queue", $sformatf("%0d %0d %0d", arr[1].hi, arr[3].hits, q[1].lo), "500 31 15");
    // 논블로킹 대입은 그 시각의 끝에 들어간다
    a.hits <= 1000; a.hi <= #5 2000;
    chk("nba before", a.show(), "-30 18 -1");
    #1 chk("nba t1", a.show(), "-30 1000 -1");
    a.bump();
    #5 chk("nba t6", $sformatf("%0d %0d %0d", a.lo, a.hits, a.hi), "-40 1001 2000");
    if (fails == 0) $display("PASS"); else $display("FAILED %0d", fails);
  end
endmodule
