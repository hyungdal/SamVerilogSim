// `+`로 길게 이은 덧셈 제약의 기본 동작: 항이 4, 5, 16, 120개인 합이 상수와 같다. 제약을 지키는지, 호출마다 답이 달라지는지 본다.
// 항이 넷 이상이면 풀이기가 sum()처럼 둘씩 묶어 더한다(cons.cpp `plusTerms`, `fold`).
class A4;
  rand byte unsigned a[4];
  constraint c { a[0] + a[1] + a[2] + a[3] == 300; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i]; return s == 300; endfunction
endclass
class A5;
  rand bit [3:0] a[5];
  constraint c { a[0] + a[1] + a[2] + a[3] + a[4] == 40; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i]; return s == 40; endfunction
endclass
class A16;
  rand shortint unsigned a[16];
  constraint c { a[0] + a[1] + a[2] + a[3] + a[4] + a[5] + a[6] + a[7] + a[8] + a[9] + a[10] + a[11] + a[12] + a[13] + a[14] + a[15] == 100000; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i]; return s == 100000; endfunction
endclass
class A120;
  rand byte unsigned a[120];
  constraint c { a[0] + a[1] + a[2] + a[3] + a[4] + a[5] + a[6] + a[7] + a[8] + a[9] + a[10] + a[11] + a[12] + a[13] + a[14] + a[15] + a[16] + a[17] + a[18] + a[19] + a[20] + a[21] + a[22] + a[23] + a[24] + a[25] + a[26] + a[27] + a[28] + a[29] + a[30] + a[31] + a[32] + a[33] + a[34] + a[35] + a[36] + a[37] + a[38] + a[39] + a[40] + a[41] + a[42] + a[43] + a[44] + a[45] + a[46] + a[47] + a[48] + a[49] + a[50] + a[51] + a[52] + a[53] + a[54] + a[55] + a[56] + a[57] + a[58] + a[59] + a[60] + a[61] + a[62] + a[63] + a[64] + a[65] + a[66] + a[67] + a[68] + a[69] + a[70] + a[71] + a[72] + a[73] + a[74] + a[75] + a[76] + a[77] + a[78] + a[79] + a[80] + a[81] + a[82] + a[83] + a[84] + a[85] + a[86] + a[87] + a[88] + a[89] + a[90] + a[91] + a[92] + a[93] + a[94] + a[95] + a[96] + a[97] + a[98] + a[99] + a[100] + a[101] + a[102] + a[103] + a[104] + a[105] + a[106] + a[107] + a[108] + a[109] + a[110] + a[111] + a[112] + a[113] + a[114] + a[115] + a[116] + a[117] + a[118] + a[119] == 5000; }
  function bit ok(); int s; s = 0; foreach (a[i]) s += a[i]; return s == 5000; endfunction
endclass
class V;   // 배열이 아닌 변수들
  rand int unsigned p, q, r, s, t, u;
  constraint lim { p < 50; q < 50; r < 50; s < 50; t < 50; u < 50; }
  constraint c { p + q + r + s + t + u == 123; }
  function bit ok(); return p + q + r + s + t + u == 123 && p < 50 && q < 50 && r < 50 && s < 50 && t < 50 && u < 50; endfunction
endclass
module top;
  initial begin
    A4 a4; A5 a5; A16 a16; A120 a120; V v; int bad, diff; byte unsigned k0[4]; byte unsigned k1[120]; int unsigned kp;
    a4 = new; bad = 0; diff = 0;
    repeat (20) begin k0 = a4.a; if (!a4.randomize() || !a4.ok()) bad++; if (k0 != a4.a) diff++; end
    $display("4 terms %s", bad || diff < 15 ? "FAIL" : "PASS");
    a5 = new; bad = 0;
    repeat (20) if (!a5.randomize() || !a5.ok()) bad++;
    $display("5 terms %s", bad ? "FAIL" : "PASS");
    a16 = new; bad = 0;
    repeat (10) if (!a16.randomize() || !a16.ok()) bad++;
    $display("16 terms %s", bad ? "FAIL" : "PASS");
    a120 = new; bad = 0; diff = 0;
    repeat (5) begin k1 = a120.a; if (!a120.randomize() || !a120.ok()) bad++; if (k1 != a120.a) diff++; end
    $display("120 terms %s", bad || diff < 5 ? "FAIL" : "PASS");
    v = new; bad = 0; diff = 0;
    repeat (20) begin kp = v.p; if (!v.randomize() || !v.ok()) bad++; if (kp != v.p) diff++; end
    $display("scalars %s", bad || diff < 10 ? "FAIL" : "PASS");
  end
endmodule
