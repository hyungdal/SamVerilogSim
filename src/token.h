// 토큰 정의
#pragma once
#include "common.h"

#define KEYWORDS_1995(X) \
  X(always) X(and) X(assign) X(begin) X(buf) X(bufif0) X(bufif1) X(case) X(casex) X(casez) X(cmos) \
  X(deassign) X(default) X(defparam) X(disable) X(edge) X(else) X(end) X(endcase) X(endfunction) \
  X(endmodule) X(endprimitive) X(endspecify) X(endtable) X(endtask) X(event) X(for) X(force) X(forever) \
  X(fork) X(function) X(highz0) X(highz1) X(if) X(ifnone) X(initial) X(inout) X(input) X(integer) X(join) \
  X(large) X(macromodule) X(medium) X(module) X(nand) X(negedge) X(nmos) X(nor) X(not) X(notif0) X(notif1) \
  X(or) X(output) X(parameter) X(pmos) X(posedge) X(primitive) X(pull0) X(pull1) X(pulldown) X(pullup) \
  X(rcmos) X(real) X(realtime) X(reg) X(release) X(repeat) X(rnmos) X(rpmos) X(rtran) X(rtranif0) \
  X(rtranif1) X(scalared) X(small) X(specify) X(specparam) X(strong0) X(strong1) X(supply0) X(supply1) \
  X(table) X(task) X(time) X(tran) X(tranif0) X(tranif1) X(tri) X(tri0) X(tri1) X(triand) X(trior) \
  X(trireg) X(vectored) X(wait) X(wand) X(weak0) X(weak1) X(while) X(wire) X(wor) X(xnor) X(xor)
#define KEYWORDS_2001(X) \
  X(automatic) X(endgenerate) X(generate) X(genvar) X(localparam) X(noshowcancelled) X(pulsestyle_ondetect) \
  X(pulsestyle_onevent) X(showcancelled) X(signed) X(unsigned)
#define KEYWORDS_2001C(X) \
  X(cell) X(config) X(design) X(endconfig) X(incdir) X(include) X(instance) X(liblist) X(library) X(use)
#define KEYWORDS_2005(X) X(uwire)
#define KEYWORDS_SV2005(X) \
  X(alias) X(always_comb) X(always_ff) X(always_latch) X(assert) X(assume) X(before) X(bind) X(bins) \
  X(binsof) X(bit) X(break) X(byte) X(chandle) X(class) X(clocking) X(const) X(constraint) X(context) \
  X(continue) X(cover) X(covergroup) X(coverpoint) X(cross) X(dist) X(do) X(endclass) X(endclocking) \
  X(endgroup) X(endinterface) X(endpackage) X(endprogram) X(endproperty) X(endsequence) X(enum) X(expect) \
  X(export) X(extends) X(extern) X(final) X(first_match) X(foreach) X(forkjoin) X(iff) X(ignore_bins) \
  X(illegal_bins) X(import) X(inside) X(int) X(interface) X(intersect) X(join_any) X(join_none) X(local) \
  X(logic) X(longint) X(matches) X(modport) X(new) X(null) X(package) X(packed) X(priority) X(program) \
  X(property) X(protected) X(pure) X(rand) X(randc) X(randcase) X(randsequence) X(ref) X(return) \
  X(sequence) X(shortint) X(shortreal) X(solve) X(static) X(string) X(struct) X(super) X(tagged) X(this) \
  X(throughout) X(timeprecision) X(timeunit) X(type) X(typedef) X(union) X(unique) X(var) X(virtual) \
  X(void) X(wait_order) X(wildcard) X(with) X(within)
#define KEYWORDS_2009(X) \
  X(accept_on) X(checker) X(endchecker) X(eventually) X(global) X(implies) X(let) X(nexttime) X(reject_on) \
  X(restrict) X(s_always) X(s_eventually) X(s_nexttime) X(s_until) X(s_until_with) X(strong) \
  X(sync_accept_on) X(sync_reject_on) X(unique0) X(until) X(until_with) X(untyped) X(weak)
#define KEYWORDS_2012(X) X(implements) X(interconnect) X(nettype) X(soft)

#define PUNCTS(X) \
  X(LParen,"(") X(RParen,")") X(LBrack,"[") X(RBrack,"]") X(LBrace,"{") X(RBrace,"}") X(Semi,";") X(Comma,",") \
  X(Dot,".") X(Colon,":") X(ColonColon,"::") X(Hash,"#") X(HashHash,"##") X(At,"@") X(AtAt,"@@") X(Quest,"?") \
  X(Assign,"=") X(Plus,"+") X(Minus,"-") X(Star,"*") X(Slash,"/") X(Percent,"%") X(StarStar,"**") \
  X(PlusPlus,"++") X(MinusMinus,"--") X(Not,"!") X(Tilde,"~") X(And,"&") X(Or,"|") X(Xor,"^") \
  X(Nand,"~&") X(Nor,"~|") X(Xnor,"~^") X(AndAnd,"&&") X(OrOr,"||") X(AndAndAnd,"&&&") \
  X(EqEq,"==") X(NotEq,"!=") X(CaseEq,"===") X(CaseNe,"!==") X(WildEq,"==?") X(WildNe,"!=?") \
  X(Lt,"<") X(Le,"<=") X(Gt,">") X(Ge,">=") X(Shl,"<<") X(Shr,">>") X(AShl,"<<<") X(AShr,">>>") \
  X(PlusEq,"+=") X(MinusEq,"-=") X(StarEq,"*=") X(SlashEq,"/=") X(PercentEq,"%=") X(AndEq,"&=") X(OrEq,"|=") \
  X(XorEq,"^=") X(ShlEq,"<<=") X(ShrEq,">>=") X(AShlEq,"<<<=") X(AShrEq,">>>=") \
  X(Arrow,"->") X(ArrowArrow,"->>") X(Equiv,"<->") X(OrMinusArrow,"|->") X(OrEqArrow,"|=>") \
  X(HashMinusHash,"#-#") X(HashEqHash,"#=#") X(ColonEq,":=") X(ColonSlash,":/") X(PlusColon,"+:") \
  X(MinusColon,"-:") X(EqArrow,"=>") X(StarArrow,"*>") X(Apos,"'") X(AposLBrace,"'{") X(Dollar,"$") \
  X(DotStar,".*") X(ParenStarParen,"(*)")

enum class T : u16 {
  Eof, Ident, SysIdent, Number, Real, Time, String,
#define X(n, s) n,
  PUNCTS(X)
#undef X
#define X(k) kw_##k,
  KEYWORDS_1995(X) KEYWORDS_2001(X) KEYWORDS_2001C(X) KEYWORDS_2005(X) KEYWORDS_SV2005(X) KEYWORDS_2009(X) KEYWORDS_2012(X)
#undef X
  Directive,   // `timescale 등 lexer가 넘기는 지시어 (text에 이름, aux에 인자 문자열)
  COUNT
};
const char* tokName(T t);

struct Token {
  vector<Token>* attr = nullptr;   // 이 토큰 앞에 붙은 (* ... *) 속성의 내용
  T k = T::Eof;
  bool spaceBefore = false, escaped = false;
  SrcLoc loc;
  Atom text = nullptr;   // 식별자/키워드 이름, 숫자 원문, 문자열 내용(이스케이프 처리됨)
  Atom aux = nullptr;    // Time: 단위, Number: 크기 부분
};

struct Seg { size_t pos; u32 file, line; bool fixed; };
struct PreOut { string text; vector<Seg> segs; };

// 여러 파일을 하나의 컴파일 단위로 전처리한다.
PreOut preprocess(const vector<string>& files, bool fresh = false);
// 라이브러리 파일을 나중에 추가로 전처리할 때 매크로 상태를 이어서 쓴다.
vector<Token> lex(const PreOut& in);
bool usesStd(const string& text);   // 내장 package std의 이름을 쓰는지
