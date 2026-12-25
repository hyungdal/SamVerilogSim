// 18.4: 객체 핸들은 randc로 선언할 수 없다
class D; endclass
class C; randc D d; endclass
module t; C c; endmodule
