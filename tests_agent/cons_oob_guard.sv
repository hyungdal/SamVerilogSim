// 조건으로 걸러 낸 범위 밖 인덱스는 실패가 아니다(18.5.8.1의 `i < a.size() - 1 -> a[i] < a[i + 1]`).
// 조건이 상태일 때(->, if, &&, ||, ?:)와 난수일 때(조건이 범위 밖 읽기를 피하는 쪽으로 정해져야 한다)를 본다.
class Sorted; rand int a[]; rand bit [7:0] f[6];
  constraint sz { a.size() inside {[4:7]}; }
  constraint c_imp { foreach (a[i]) i < a.size() - 1 -> a[i] < a[i + 1]; }
  constraint c_if  { foreach (f[i]) if (i > 0) f[i] > f[i - 1]; }
  constraint c_or  { foreach (f[i]) i == 5 || f[i + 1] - f[i] >= 2; }
  constraint c_and { foreach (a[i]) !(i >= 2 && a[i - 2] >= a[i]); }
  constraint c_sel { foreach (a[i]) a[i] >= (i == 0 ? -50 : a[i - 1]) && a[i] <= 50; }
endclass
class St; int s[3] = '{5, 6, 7}; int k = 3; rand int y; rand bit g; rand bit [1:0] j;
  constraint c_imp { k < 3 -> y == s[k]; }
  constraint c_if  { if (k < 3) y == s[k]; else y == -1; }
  constraint c_sel { y == (k < 3 ? s[k] : -1); }
  constraint c_and { !(k < 3 && s[k] == y) ; y < 0; }
  constraint c_bad { k <= 3 -> y == s[k]; }                // 조건이 참이라 읽는다
  constraint c_rg  { g -> y == s[k]; }                     // 난수 조건: g는 0이어야 한다
  constraint c_rsel { y == (g ? s[k] : 9); }               // g는 0, y는 9
  constraint c_ror { g || y == s[k]; }                     // g는 1
  constraint c_rj  { j != 3 -> y == s[k]; }                // j는 3
endclass
module t;
  Sorted so = new; St st = new; int n = 0, bad = 0;
  task chk(string name, bit ok); n++; if (!ok) begin bad++; $display("FAIL %s", name); end endtask
  function bit sorted_ok(); 
    foreach (so.a[i]) if (i > 0 && !(so.a[i - 1] < so.a[i])) return 0;
    foreach (so.a[i]) if (so.a[i] < -50 || so.a[i] > 50) return 0;
    foreach (so.f[i]) if (i > 0 && so.f[i] - so.f[i - 1] < 2) return 0;
    return so.a.size() >= 4 && so.a.size() <= 7;
  endfunction
  initial begin
    repeat (30) begin chk("sorted randomize", so.randomize()); chk("sorted values", sorted_ok()); end
    st.constraint_mode(0);
    st.c_imp.constraint_mode(1); chk("state ->", st.randomize()); st.k = 1; chk("state -> in range", st.randomize() && st.y == 6); st.k = 3; st.c_imp.constraint_mode(0);
    st.c_if.constraint_mode(1);  chk("state if", st.randomize() && st.y == -1); st.k = 0; chk("state if in range", st.randomize() && st.y == 5); st.k = 3; st.c_if.constraint_mode(0);
    st.c_sel.constraint_mode(1); chk("state ?:", st.randomize() && st.y == -1); st.k = 2; chk("state ?: in range", st.randomize() && st.y == 7); st.k = 3; st.c_sel.constraint_mode(0);
    st.c_and.constraint_mode(1); chk("state &&", st.randomize() && st.y < 0); st.c_and.constraint_mode(0);
    st.c_bad.constraint_mode(1); chk("true guard reads out of range", !st.randomize()); st.k = 4; chk("false guard", st.randomize()); st.k = 3; st.c_bad.constraint_mode(0);
    st.c_rg.constraint_mode(1);  repeat (10) chk("random guard is forced off", st.randomize() && st.g == 0); st.c_rg.constraint_mode(0);
    st.c_rsel.constraint_mode(1); repeat (10) chk("random ?: takes the other arm", st.randomize() && st.g == 0 && st.y == 9); st.c_rsel.constraint_mode(0);
    st.c_ror.constraint_mode(1); repeat (10) chk("random || is forced on", st.randomize() && st.g == 1); st.c_ror.constraint_mode(0);
    st.c_rj.constraint_mode(1);  repeat (10) chk("random compare guard", st.randomize() && st.j == 3);
    st.k = 2; st.j.rand_mode(0); st.j = 1; repeat (5) chk("guard on and in range", st.randomize() && st.y == 7); st.k = 3; chk("guard on and out of range", !st.randomize() && st.y == 7); st.j = 3; chk("guard off as state", st.randomize());
    $display("%0d checks, %0d bad", n, bad);
    if (!bad) $display("PASS");
  end
endmodule
