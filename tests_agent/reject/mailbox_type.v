// 15.4.9: 형을 정한 mailbox에는 다른 타입을 넣을 수 없다
module t; mailbox #(string) m = new; initial m.put(3.5); endmodule
