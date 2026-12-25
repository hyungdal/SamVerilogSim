// unique인 배열의 원소를 모두 더한 합(정렬된 쪽으로 푼다, DESIGN.md "unique와 합")의 기본 동작.
// 합이 가장 작은 합에 가까운 경우(7비트 70개, 10비트 50개), 가운데쯤인 경우, with 절이 없는 합. 호출마다 답이 달라지는지도 본다.
// 고치기 전 빌드는 10비트 50개에서 시간 안에 끝나지 않는다.
class T7;   // 가장 작은 합(0+…+69 = 2415)보다 20 크다
  rand bit [6:0] a[70];
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == 2415 + 20; }
endclass
class T10;  // 값의 범위(1024)가 넓어도 합이 빠듯하면 같은 문제다: 0+…+49 = 1225
  rand bit [9:0] a[50]; int k;
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == k; }
endclass
class M8;   // 가운데쯤의 합
  rand byte unsigned a[24];
  constraint u { unique {a}; }
  constraint s { a.sum() with (int'(item)) == 3000; }
endclass
class Own;  // with가 없으면 합은 원소의 폭(6비트)에서 돈다
  rand bit [5:0] a[20]; bit [5:0] k;
  constraint u { unique {a}; }
  constraint s { a.sum() == k; }
endclass
module top;
  function automatic bit distinct(int v[]);
    foreach (v[i]) foreach (v[j]) if (i < j && v[i] == v[j]) return 0;
    return 1;
  endfunction
  initial begin
    T7 t7; T10 t10; M8 m; Own o; int bad, s, v[], prev[], diff; bit [5:0] s6;
    t7 = new; bad = 0;
    if (!t7.randomize()) bad++;
    s = 0; v = new[70]; foreach (t7.a[i]) begin s += t7.a[i]; v[i] = t7.a[i]; if (t7.a[i] > 89) bad++; end   // 69 + 20보다 큰 값은 있을 수 없다
    if (s != 2435 || !distinct(v)) bad++;
    $display("70 x 7 bits, tight %s", bad ? "FAIL" : "PASS");

    t10 = new; bad = 0; diff = 0; t10.k = 1225 + 75; v = new[50];
    repeat (2) begin
      prev = v; if (!t10.randomize()) bad++;
      s = 0; foreach (t10.a[i]) begin s += t10.a[i]; v[i] = t10.a[i]; if (v[i] != prev[i]) diff++; end
      if (s != 1300 || !distinct(v)) bad++;
    end
    $display("50 x 10 bits, tight %s", bad ? "FAIL" : "PASS");
    $display("answers differ %s", diff > 50 ? "PASS" : "FAIL");

    m = new; bad = 0; diff = 0; v = new[24];
    repeat (6) begin
      prev = v; if (!m.randomize()) bad++;
      s = 0; foreach (m.a[i]) begin s += m.a[i]; v[i] = m.a[i]; if (v[i] != prev[i]) diff++; end
      if (s != 3000 || !distinct(v)) bad++;
    end
    $display("24 x 8 bits, middle %s", bad ? "FAIL" : "PASS");
    $display("answers differ %s", diff > 24 * 4 ? "PASS" : "FAIL");

    o = new; bad = 0; v = new[20];
    for (int k = 0; k < 64; k += 9) begin
      o.k = k; if (!o.randomize()) bad++;
      s6 = 0; foreach (o.a[i]) begin s6 += o.a[i]; v[i] = o.a[i]; end
      if (s6 != o.k || !distinct(v)) bad++;
    end
    $display("sum in own width %s", bad ? "FAIL" : "PASS");
  end
endmodule
