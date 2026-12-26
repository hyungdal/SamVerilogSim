// product()의 마디를 셈으로 굳히기의 경계(세션 47): 폭에서 잘려 도는 곱(참값은 2^32의 배수인데 결과는 0), 0이 낀 곱, 8비트로 잘리는 곱, 원소 둘·하나,
// 굳은 원소뿐인 곱, 64비트를 넘는 결과(미루지 않는 길), 항이 원소의 식인 곱, 값이 하나뿐인 원소가 섞인 곱.
class Wrap;   // 원소가 모두 1 이상인데 32비트 곱이 0: 참값이 2^32의 배수여야 한다(4가 16개면 된다)
  rand int a[40];
  constraint r { foreach (a[i]) a[i] inside {[1:4]}; }
  constraint c { a.product() == 0; }
endclass
class Zero;   // 0이 될 수 있는 원소: 곱이 0이면 하나 이상이 0이다
  rand int a[20]; int t;
  constraint r { foreach (a[i]) a[i] inside {[0:3]}; }
  constraint c { a.product() == t; }
endclass
class Byte;   // 8비트 곱은 8비트에서 잘린다: 2 * 3 * 5 * 7 * 2 = 420 = 164 (mod 256)
  rand bit [7:0] a[5];
  constraint r { foreach (a[i]) a[i] inside {[2:7]}; }
  constraint c { a.product() == 8'd164; }
endclass
class Few #(int N = 2);
  rand int a[N]; int t;
  constraint r { foreach (a[i]) a[i] inside {[-6:6]}; }
  constraint c { a.product() == t; }
endclass
class Wide;   // 결과가 70비트: 64비트를 넘는 곱은 미루지 않고 전처럼 온 폭의 곱셈기로 편다(느리므로 원소를 적게 둔다)
  rand bit [3:0] a[8];
  constraint r { foreach (a[i]) a[i] inside {[1:15]}; }
  constraint c { a.product() with (70'(item)) == 70'd15 ** 8; }
endclass
class Expr;   // 항이 원소의 식
  rand int a[16];
  constraint r { foreach (a[i]) a[i] inside {[0:3]}; }
  constraint c { a.product() with (item + 1) == 4096; }
endclass
class One;   // 값이 하나뿐인 원소가 섞여 있다
  rand int a[10];
  constraint r { foreach (a[i]) if (i % 2) a[i] == 3; else a[i] inside {[1:5]}; }
  constraint c { a.product() == 243 * 100; }
endclass
module top;
  Wrap wr = new; Zero z = new; Byte b = new; Few #(2) f2 = new; Few #(1) f1 = new; Wide wd = new; Expr e = new; One o = new;
  int bad, nz; longint p; bit [7:0] p8; bit [69:0] p70; bit [127:0] big;
  initial begin
    bad = 0;
    repeat (3) begin
      if (!wr.randomize()) bad++;
      big = 1; foreach (wr.a[i]) begin big *= wr.a[i]; if (wr.a[i] < 1 || wr.a[i] > 4) bad++; end
      if (big[31:0] != 0 || big == 0) bad++;
    end
    $display("product wraps to zero %s", bad ? "FAIL" : "PASS");
    bad = 0; z.t = 0;
    repeat (3) begin
      if (!z.randomize()) bad++;
      nz = 0; foreach (z.a[i]) begin if (z.a[i] == 0) nz++; if (z.a[i] < 0 || z.a[i] > 3) bad++; end
      if (nz == 0) bad++;
    end
    z.t = 3 * 3 * 2;
    repeat (3) begin
      if (!z.randomize()) bad++;
      p = 1; foreach (z.a[i]) p *= z.a[i];
      if (p != 18) bad++;
    end
    $display("zero among the elements %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!b.randomize()) bad++;
      p8 = 1; foreach (b.a[i]) begin p8 *= b.a[i]; if (b.a[i] < 2 || b.a[i] > 7) bad++; end
      if (p8 != 8'd164) bad++;
    end
    $display("8-bit product %s", bad ? "FAIL" : "PASS");
    bad = 0; f2.t = -30; repeat (3) if (!f2.randomize() || f2.a[0] * f2.a[1] != -30) bad++;
    f2.t = 37; if (f2.randomize()) bad++;
    f1.t = -5; if (!f1.randomize() || f1.a[0] != -5) bad++; f1.t = 7; if (f1.randomize()) bad++;
    $display("two elements and one element %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!wd.randomize()) bad++;
      p70 = 1; foreach (wd.a[i]) begin p70 *= wd.a[i]; if (wd.a[i] != 15) bad++; end
      if (p70 != 70'd15 ** 8) bad++;
    end
    $display("70-bit product %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!e.randomize()) bad++;
      p = 1; foreach (e.a[i]) begin p *= e.a[i] + 1; if (e.a[i] < 0 || e.a[i] > 3) bad++; end
      if (p != 4096) bad++;
    end
    $display("terms are expressions %s", bad ? "FAIL" : "PASS");
    bad = 0;
    repeat (3) begin
      if (!o.randomize()) bad++;
      p = 1; foreach (o.a[i]) begin p *= o.a[i]; if (i % 2 ? o.a[i] != 3 : (o.a[i] < 1 || o.a[i] > 5)) bad++; end
      if (p != 24300) bad++;
    end
    $display("elements with one value %s", bad ? "FAIL" : "PASS");
  end
endmodule
