// args: -gspecify
// $skew, $timeskew, $fullskew(31.4.1~31.4.3)와 $nochange(31.4.6)
`timescale 1ns/1ns
module skews(input r, d);   // r은 10, 30, 50, 70, 80에, d는 17, 20, 30, 53, 60, 84에 오른다
  specify
    $skew(posedge r, posedge d, 5);                        // 데이터마다: 17 20 60
    $timeskew(posedge r, posedge d, 5);                    // 한계가 지나면 바로 알리고 쉰다: 15 75
    $timeskew(posedge r, posedge d, 5, , 1, 0);            // 데이터가 와야 알리고 쉰다: 17 60
    $timeskew(posedge r, posedge d, 5, , 1, 1);            // $skew와 같다: 17 20 60
    $fullskew(posedge r, posedge d, 5, 7);                 // 기준 뒤 5, 데이터 뒤 7: 15 27 67 75
    $fullskew(posedge r, posedge d, 5, 7, , 1, 0);         // 늦은 사건이 새 구간을 연다: 17 70
  endspecify
endmodule
module gated(input r, d, en);   // 200을 뺀 시각으로 r은 10(en=1), 12(en=0), 30(en=1)에, d는 40에 오른다
  specify
    $timeskew(posedge r &&& en, posedge d, 5);             // 조건이 거짓인 기준이 12에 멈춘다: 35
    $timeskew(posedge r &&& en, posedge d, 5, , 0, 1);     // 멈추지 않는다: 15 35
    $fullskew(posedge r &&& en, posedge d, 5, 50);         // 35. d가 40에 새 구간을 열어 90
    $fullskew(posedge r &&& en, posedge d, 5, 50, , 0, 1); // 15 35 90
  endspecify
endmodule
module hold(input c, d);   // 300을 뺀 시각으로 c는 20~30과 50~60에 1이고, d는 17, 20, 22, 30, 33, 55, 58에 바뀐다
  specify
    $nochange(posedge c, d, 0, 0);      // (20, 30) (50, 60): 22 55 58
    $nochange(posedge c, d, 5, 0);      // (15, 30) (45, 60): 17과 20은 앞 에지에서 알린다
    $nochange(posedge c, d, 0, 4);      // (20, 34) (50, 64): 22 30 33 55 58
    $nochange(posedge c, d, -2, -2);    // (22, 28) (52, 58): 55. 뒤 에지가 와야 알 수 있다
    $nochange(negedge c, d, 0, 0);      // (30, 50): 33
  endspecify
endmodule
module tb;
  reg r = 0, d = 0, gr = 0, gd = 0, en = 1, c = 0, x = 0; integer i;
  skews s(r, d); gated g(gr, gd, en); hold h(c, x);
  initial begin #10 r = 1; #1 r = 0; #19 r = 1; #1 r = 0; #19 r = 1; #1 r = 0; #19 r = 1; #1 r = 0; #9 r = 1; #1 r = 0; end
  initial begin #17 d = 1; #1 d = 0; #2 d = 1; #1 d = 0; #9 d = 1; #1 d = 0; #22 d = 1; #1 d = 0; #6 d = 1; #1 d = 0; #23 d = 1; #1 d = 0; end
  initial begin #210 gr = 1; #1 gr = 0; en = 0; #1 gr = 1; #1 gr = 0; en = 1; #17 gr = 1; #10 gd = 1; end
  initial begin #320 c = 1; #10 c = 0; #20 c = 1; #10 c = 0; end
  initial begin #317 x = 1; #3 x = 0; #2 x = 1; #8 x = 0; #3 x = 1; #22 x = 0; #3 x = 1; end
  initial #1000 $finish;
endmodule
