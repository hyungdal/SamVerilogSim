#pragma once
#include "ast.h"

// randsequence 구조
struct RsProd { enum K : u8 { Name, Code, If, Repeat, Case } k = Name; SrcLoc loc; Atom name = nullptr; ast::Expr* call = nullptr; ast::Expr* e = nullptr; ast::Stmt* code = nullptr; vector<RsProd*> sub; vector<vector<ast::Expr*>> labels; };
struct RsRule { bool randJoin = false; ast::Expr* joinExpr = nullptr; vector<RsProd*> prods; ast::Expr* weight = nullptr; ast::Stmt* code = nullptr; };
struct RsProduction { Atom name; SrcLoc loc; ast::TypeSpec* ret = nullptr; vector<ast::VarDecl*> ports; vector<RsRule> rules; };
struct RandSeq { Atom top = nullptr; vector<RsProduction> prods; };

bool binaryAfterBrace(T t);

struct Parser {
  vector<Token> toks; size_t p = 0; ParseResult& res; bool fromLib = false;
  bool noLe = false, noArrow = false, noIndex = false, noParam = false, noWith = false, allowMtm = false;
  // 지시어 상태
  int unitExp = 0, precExp = 0; bool hasTs = false, tsDir = false; T defNet = T::kw_wire; bool noDefNet = false, cell = false; T unconn = T::Eof;
  vector<ast::ModuleDecl*> modStack; int genDepth = 0;   // genDepth: 몇 겹의 generate 블록 안인지
  static bool sv() { return opt.gen > 2005; }
  static void reqSV(SrcLoc l, const char* what) { if (!sv()) errorAt(l, "%s requires SystemVerilog", what); }
  void attributes(size_t from, vector<ast::Item*>& items);

  Parser(vector<Token> t, ParseResult& r) : toks(std::move(t)), res(r) { static u32 seq = 0; for (Token& k : toks) k.loc.seq = ++seq; }
  const Token& cur() const { return toks[p]; }
  const Token& at(size_t n) const { return toks[std::min(p + n, toks.size() - 1)]; }
  bool is(T t) const { return toks[p].k == t; }
  bool accept(T t) { if (toks[p].k == t) { p++; return true; } return false; }
  void need(T t) { if (toks[p].k != t) unexpected(tokName(t)); p++; }
  void need2(T t) { need(t); }
  SrcLoc loc() const { return toks[p].loc; }
  [[noreturn]] void unexpected(const char* want);
  static ast::Expr* mk(ast::EK k, SrcLoc l);
  static ast::Stmt* mkS(ast::SK k, SrcLoc l);
  Atom ident(const char* what = "identifier");
  void endLabel(Atom name);
  size_t skipBal(size_t q); void anyOrder(size_t to); size_t skipNamedType(size_t q); bool looksLikeDecl(size_t q);
  static bool isTypeKw(T t); static bool isNetKw(T t); static bool isAssignOp(T t);

  vector<ast::Dim> packedDims(); vector<ast::Dim> unpackedDims(); ast::Dim dim(bool packed);
  ast::Expr* namedTypeExpr(); ast::TypeSpec* dataType(bool implicitOk);
  vector<ast::ParamArg> paramArgs();

  ast::Expr* expr(); ast::Expr* binary(int prec); ast::Expr* unary(); ast::Expr* postfix(ast::Expr* e, bool noParams = false); ast::Expr* primary();
  ast::Expr* pattern(); ast::Expr* matchesTail(ast::Expr* l); vector<ast::Expr*> rangeList(); ast::Expr* rangeOrExpr();
  void callArgs(ast::Expr* c); ast::Expr* exprOrType(); ast::Expr* exprOrTypeKey(); ast::Expr* minTypMax(bool typeOk); ast::Expr* minTypMaxE();
  ast::Expr* delayValue(); vector<ast::Expr*>* delay3(); ast::Expr* eventExpr(); vector<ast::Expr*> eventList(); bool eventControl(vector<ast::Expr*>& ev);

  bool isBlockDecl(); void blockDecl(vector<ast::VarDecl*>& decls, vector<ast::Item*>& items); vector<ast::VarDecl*> varDecls();
  ast::Stmt* block(T close, ast::Stmt* s); ast::Stmt* stmt(); ast::Stmt* stmt1(); ast::Stmt* stmtOrNull(); ast::Expr* lvalue();
  ast::Stmt* assignOrCall(bool allowNb); void intraDelay(ast::Stmt* s); void actionBlock(ast::Stmt*& pass, ast::Stmt*& fail);
  ast::Expr* foreachHead(vector<ast::Expr*>& vars); ast::Stmt* randSequence(); ast::Stmt* rsCode();

  // 항목 (parser_items.cpp)
  static ast::Item* mkI(ast::IK k, SrcLoc l);
  void compilationUnit(); void directive();
  ast::ModuleDecl* module(bool isExtern); ast::ModuleDecl* primitiveDecl(); ast::Item* configDecl();
  void paramPorts(vector<ast::VarDecl*>& params); void paramDecl(vector<ast::Item*>& items); void ansiPorts(ast::ModuleDecl* m); void nonAnsiPorts(ast::ModuleDecl* m);
  void moduleItems(vector<ast::Item*>& items, T close); void moduleItem(vector<ast::Item*>& items, bool gen);
  ast::Item* typedefDecl(); void importDecl(vector<ast::Item*>& items); ast::Item* letDecl();
  void netDecl(vector<ast::Item*>& items); void portDecl(vector<ast::Item*>& items); void varItems(vector<ast::Item*>& items);
  void drive(T& s0, T& s1); bool isStrength(T t);
  void instance(vector<ast::Item*>& items); void gate(vector<ast::Item*>& items); vector<ast::PortConn> connections();
  ast::Item* genIf(); ast::Item* genFor(); ast::Item* genCase(); ast::Item* genBody();
  ast::FuncDecl* function(bool proto, bool inClass); vector<ast::VarDecl*> tfPorts(); size_t tfBody(ast::FuncDecl* f, T close);
  ast::Item* classDecl(bool isVirtual); void classItem(ast::ClassDecl* c);
  ast::ConstraintDecl* constraint(); vector<ast::ConsItem*> constraintBlock(); ast::ConsItem* consItem(); vector<ast::ConsItem*> consSet();
  ast::Item* covergroup(); void coverItems(ast::CoverGroup* g); ast::BinDef binDef(bool cross); ast::Expr* selectExpr();
  ast::Item* clocking(); ast::Item* propertyDecl(bool seq); ast::Item* concurrentAssert(); ast::PropExpr* propertySpec();
  ast::PropExpr* prop(int prec = 0); ast::PropExpr* propPrimary(); ast::PropExpr* seqExpr(int prec); ast::PropExpr* seqPrimary(); ast::PropExpr* mkP(ast::PropExpr::K k, SrcLoc l);
  void seqRepeat(ast::PropExpr*& e); void cycleRange(ast::PropExpr* e);
  ast::Item* specify(); ast::Item* bindDecl(); ast::Item* modportDecl(); void skipTo(T t);
  int timeLit(SrcLoc l, const string& s);
  int genCount = 0;
};
