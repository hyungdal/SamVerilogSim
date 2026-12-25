// 18.5.1: extern으로 선언한 제약은 클래스 밖에 정의가 있어야 한다
class C; rand int x; extern constraint c; endclass
module t; C c; endmodule
