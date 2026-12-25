// 뿌리의 값이 굳지 않은 큰 합(`sum() < k`, `sum() > k`, `inside`)에서 합의 값을 먼저 고르는 풀이(cons.cpp `rootFirst`, DESIGN.md "마디 먼저 굳히기")의 기본 동작.
// 제약이 맞는지, 호출마다 합과 원소가 달라지는지, 원소가 양 끝(0과 255)으로 쏠리지 않는지를 본다.
// 고치기 전 빌드는 합이 늘 한계 바로 옆의 한 값이고 원소 대부분이 0 아니면 큰 값이며, 호출당 4~12초라 시간 안에 끝나지 않는다.
class B;
  rand bit [7:0] a[1024]; int mode;
  constraint c {
    mode == 0 -> a.sum() with (int'(item)) < 16000;
    mode == 1 -> a.sum() with (int'(item)) > 200000;
    mode == 2 -> a.sum() with (int'(item)) inside {[100000:101000]};
    mode == 3 -> a.sum() with (int'(item)) <= 16000;
    mode == 4 -> a.sum() with (int'(item)) >= 200000;
  }
endclass
module top;
  function automatic int total(B b); int s = 0; foreach (b.a[i]) s += b.a[i]; return s; endfunction
  initial begin
    B b; int bad, s, zero, big, low, diff, prev[1024], seen[$];
    string name[5] = '{"less than", "greater than", "inside", "at most", "at least"};
    b = new;
    for (int m = 0; m < 5; m++) begin
      b.mode = m; bad = 0; zero = 0; big = 0; low = 0; diff = 0; seen.delete();
      repeat (3) begin
        if (!b.randomize()) bad++;
        s = total(b); seen.push_back(s);
        foreach (b.a[i]) begin if (b.a[i] == 0) zero++; if (b.a[i] > 150) big++; if (b.a[i] < 100) low++; if (b.a[i] != prev[i]) diff++; prev[i] = b.a[i]; end
        case (m)
          0: if (!(s < 16000)) bad++;
          1: if (!(s > 200000)) bad++;
          2: if (!(s >= 100000 && s <= 101000)) bad++;
          3: if (!(s <= 16000)) bad++;
          4: if (!(s >= 200000)) bad++;
        endcase
      end
      $display("%s: constraint %s", name[m], bad ? "FAIL" : "PASS");
      $display("%s: answers differ %s", name[m], diff > 3 * 1024 / 2 ? "PASS" : "FAIL");
      $display("%s: sums differ %s", name[m], seen[0] != seen[1] || seen[1] != seen[2] ? "PASS" : "FAIL");
      // 평균이 15.6인 합: 0은 드물고 150을 넘는 값은 거의 없다. 평균이 195인 합: 100보다 작은 값은 드물다. 평균이 98인 합: 0은 드물다
      case (m)
        0, 3: $display("%s: spread %s", name[m], zero < 3 * 300 && big < 3 * 10 ? "PASS" : "FAIL");
        1, 4: $display("%s: spread %s", name[m], low < 3 * 150 && zero < 3 * 10 ? "PASS" : "FAIL");
        2: $display("%s: spread %s", name[m], zero < 3 * 100 && big < 3 * 320 ? "PASS" : "FAIL");
      endcase
    end
  end
endmodule
