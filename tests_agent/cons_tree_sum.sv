// 큰 배열의 sum() 제약, 기본 동작: 원소 수가 2의 거듭제곱이든 아니든(둘씩 묶어 더하는 트리의 모양이 달라진다) 합이 맞아야 한다.
// 값이 아니라 제약을 지키는지만 본다. 예전에는 바이트 128개에 호출당 20초가 넘게 걸렸다(verify.sh의 30초 한도에 걸린다).
class Sum;
  rand byte unsigned a[];
  int n, k;
  constraint c { a.size() == n; a.sum() with (int'(item)) == k; }
  function bit ok();
    int s; s = 0;
    if (a.size() != n) return 0;
    foreach (a[i]) s += a[i];
    return s == k;
  endfunction
endclass

class Wide;   // 32비트 원소를 64비트로 더한다
  rand int unsigned a[64];
  constraint c { a.sum() with (longint'(item)) == 64'd5_000_000_000; }
  function bit ok(); longint s; s = 0; foreach (a[i]) s += a[i]; return s == 64'd5_000_000_000; endfunction
endclass

module top;
  int sizes[] = '{1, 2, 3, 5, 7, 8, 9, 31, 64, 100, 127, 128, 129, 255, 256, 300};
  initial begin
    Sum s; Wide w; int bad, differ; byte unsigned prev[];
    s = new; bad = 0;
    foreach (sizes[j]) begin
      s.n = sizes[j]; s.k = 100;
      repeat (2) if (!s.randomize() || !s.ok()) begin bad++; $display("size %0d", sizes[j]); end
    end
    $display("sizes %s", bad ? "FAIL" : "PASS");

    // 합이 달라져도: 0, 1, 원소 수보다 조금 큰 값, 큰 값
    bad = 0; s.n = 128;
    foreach (sizes[j]) begin s.k = sizes[j] * 37; if (!s.randomize() || !s.ok()) bad++; end
    $display("targets %s", bad ? "FAIL" : "PASS");

    // 해가 아주 많으니 호출마다 같은 답만 나오면 안 된다
    bad = 0; differ = 0; s.n = 128; s.k = 1000;
    repeat (10) begin
      if (!s.randomize() || !s.ok()) bad++;
      if (prev.size() == s.a.size() && prev != s.a) differ++;
      prev = s.a;
    end
    $display("varies %s", bad || differ < 5 ? "FAIL" : "PASS");

    w = new; bad = 0;
    repeat (3) if (!w.randomize() || !w.ok()) bad++;
    $display("wide %s", bad ? "FAIL" : "PASS");
  end
endmodule
