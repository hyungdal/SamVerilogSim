// Elaboration: 계층 생성, 이름/타입 결정, 식과 문장을 실행 노드로 변환
#pragma once
#include <set>
#include "rt.h"
#include "parser.h"

struct BX;
struct Symbol {
  enum K : u8 { Param, Var, Net, TypeS, Func, ScopeS, ScopeArr, EnumC, ClassS, Genvar, Local, Prop, Modport, Clocking, Property, Sequence, Let, CoverG, FwdType, NetType, ClockVar, Specparam, GateS } k = Var;
  Atom name = nullptr; SrcLoc loc; Scope* sc = nullptr; u8 state = 0;     // 0 미결정, 1 결정 중, 2 완료
  ast::VarDecl* vd = nullptr; ast::TypeSpec* ts = nullptr; const vector<ast::Dim>* dims = nullptr; ast::Item* item = nullptr;
  Type* ty = nullptr; Value val; bool unsizedParam = false;
  Signal* sig = nullptr; FuncInfo* fn = nullptr; Scope* scope = nullptr; vector<Scope*> arr; i64 al = 0, ar = 0;
  FrameInfo* fi = nullptr; u32 slot = 0; u32 idx = 0; ClassType* cls = nullptr; ast::ClassDecl* cdecl = nullptr; std::unordered_map<string, ClassType*>* specs = nullptr;
  bool isRef = false, isConst = false, isPort = false, isStatic = false, isLocalAcc = false, isProt = false, waited = false, implicitNet = false, usedProc = false, ansi = false; ast::Dir dir = ast::Dir::None;
  bool hasOvr = false; Value ovr; Type* ovrTy = nullptr; bool ovrUnsized = false; ast::Expr* ovrE = nullptr; Scope* ovrSc = nullptr;
  Atom strLit = nullptr;               // 문자열 상수로 정한 파라미터의 원문
  BX* alias = nullptr;                 // foreach 변수나 let 인자처럼 식으로 대체되는 이름
  void* aux = nullptr; Scope* modportScope = nullptr; Atom viaModport = nullptr; ast::VarDecl* vd2 = nullptr; ast::EnumItem* ei = nullptr;
};

struct Import { Scope* pkg; SrcLoc loc = {}; };
struct PortInfo { Atom name; Symbol* sym; ast::Expr* e; ast::Dir dir; SrcLoc loc; ast::VarDecl* vd; bool isIf = false; };
bool sameRange(const Type* a, const Type* b);
struct PendDefparam { vector<std::pair<Atom, vector<i64>>> path; ast::Expr* val; Scope* sc; SrcLoc loc; bool *used, *found; };
struct Scope : Obj {
  enum K : u8 { Root, Unit, Package, Module, Interface, Program, GenBlk, Block, Func, Class, Checker, ClockingB } k = Module;
  Atom name = nullptr; Scope* parent = nullptr; Scope* lex = nullptr; ast::ModuleDecl* mod = nullptr; SrcLoc loc;
  std::unordered_map<Atom, Symbol*> syms; vector<Symbol*> order; vector<Import> stars; vector<Scope*> kids; std::unordered_map<Atom, Symbol*> exported; std::set<std::pair<Scope*, Atom>> imported; std::unordered_map<Atom, u32> impSeq;   // 이름으로 import한 위치
 
  int unitExp = 0, precExp = 0; ClassType* cls = nullptr; FuncInfo* fn = nullptr; FrameInfo* fi = nullptr;  // fi: 자동 변수가 놓이는 프레임(없으면 정적)
  bool automatic_ = false; i64 arrIdx = 0; bool isArr = false; int genCount = 0; bool isProgram = false;
  std::unordered_map<const ast::Stmt*, Scope*> blocks; vector<PendDefparam> defparams;
  vector<ast::Item*> work; vector<PortInfo> ports; std::unordered_map<const void*, FrameInfo*> fis; const ast::InstDecl* inst = nullptr; Scope* connScope = nullptr; i64 connIdx = -1; u32 connN = 1;
  Symbol* defClocking = nullptr; ast::Expr* defDisable = nullptr; const void* codeKey = nullptr; vector<ast::Item*> covItems;
  Scope* modScope() { Scope* s = this; while (s->k == GenBlk || s->k == Block || s->k == Func || s->k == ClockingB) s = s->parent; return s; }
  bool procedural() const { return k == Block || k == Func; }
};

struct ConstraintInfo { Atom name; ast::ConstraintDecl* d; Scope* sc; ClassType* cls; int idx; bool isStatic; };
struct ClassType {
  Atom name; ast::ClassDecl* decl; Symbol* sym; Scope* scope = nullptr; ClassType* base = nullptr; Type* ty = nullptr; vector<Symbol*> props; vector<FuncInfo*> vt; std::unordered_map<Atom, int> vidx;
  FuncInfo* ctor = nullptr; vector<ClassType*> ifaces; u8 layout = 0; bool isVirtual = false; vector<ConstraintInfo> cons; string specName; vector<ast::VarDecl*> dummy; int id = 0; bool bodies = false; int depth = 0; u32 objSeq = 0;
  void* randInfo = nullptr; int builtin = 0;    // 1 mailbox, 2 semaphore, 3 process
  vector<Value> propInit; bool initReady = false; Type* mboxT = nullptr;
};

enum class BO : u8 {
  Const, Sig, Local, Prop, This, Elem, Field, Sel, StrIdx, VifSig, Un, Bin, Cond, Concat, Repl, Stream, Conv, Call, Sys, Method, New, NewArr, NewCopy, Inside, AssignE, IncDec,
  Agg, Slice, TypeR, ScopeR, Dollar, Null, SuperR, ModR, StrCat, PatDefault, Func, Assoc, Clk, Sampled, Match, TaggedE, Unbased, VMember, Randomize, LhsVal
};
struct BX {
  BO op; Type* ty; SrcLoc loc; T t = T::Eof; vector<BX*> k; Value cv; bool isConst = false, unsized = false, paren = false, isLit = false;
  Symbol* sym = nullptr; Signal* sig = nullptr; i64 n = 0, n2 = 0; u32 sw = 0; Atom name = nullptr; FuncInfo* fn = nullptr; void* aux = nullptr; bool flag = false, flag2 = false; ast::Expr* ast = nullptr; Scope* sc = nullptr;
};

struct NetLeaf { vector<struct Driver*> drv; Resolver* res = nullptr; };
struct Driver { Signal* sig; u32 leaf; i64 lsb; u32 w; struct CaNode* ca = nullptr; u8 s0 = 6, s1 = 6; int idx = -1; Resolver* res = nullptr; bool isIv = false; SrcLoc loc; };

struct LoopCtx { vector<int> brk, cont; size_t depth; int fork; };
struct ProcDef { Code* c; Scope* sc; T kind; SrcLoc loc; bool push = false; };   // push: 시각 0에 먼저 대기에 들어가는 always
struct EnclBlock { Scope* s; size_t depth; int fork; bool jump; vector<int> out; };   // 바깥 블록. jump: disable을 점프로 바꿔도 되는지
struct WriteSpan { size_t r0, r1, w0, w1; };   // 읽기 로그 [r0,r1)에서 쓰기 로그 [w0,w1)의 신호는 감시하지 않는다
struct RWLog { vector<BX*> r, w; vector<WriteSpan> spans; };
struct CodeGen {   // 코드 하나를 만드는 동안의 상태
  vector<EnclBlock> encl; RWLog* rw = nullptr;
  Code* c; Scope* sc; FrameInfo* fi; vector<LoopCtx> loops; size_t depth = 0; FuncInfo* fn = nullptr; vector<int> rets; int forkDepth = 0; bool isFinal = false, isComb = false, blocks = false; vector<BX*>* log = nullptr; T kind = T::Eof; struct RsCtx* rs = nullptr;
};

struct WithInfo { Signal* it = nullptr; Signal* ix = nullptr; BX* e = nullptr; };   // 배열 메서드의 with 절
struct Elab {
  ParseResult& pr; std::unordered_map<Atom, ast::ModuleDecl*> mods; std::unordered_map<Atom, Scope*> pkgs; std::unordered_map<Atom, ast::ModuleDecl*> pkgDecls;
  std::unordered_map<ast::ModuleDecl*, Scope*> units; vector<Scope*> unitList; Scope* unitOf(const Scope* s) { for (; s; s = s->lex) if (s->k == Scope::Unit) return const_cast<Scope*>(s); return unit; } Scope* unit = nullptr; Scope* root = nullptr; vector<Scope*> tops; vector<Scope*> insts; int minPrec = 100; bool hasForce = false;
  vector<FuncInfo*> fnQueue; vector<ClassType*> classes; struct Init { Symbol* s; Scope* sc; }; vector<Init> inits; bool running = false; std::map<Atom, vector<ast::Item*>> binds; vector<std::pair<Scope*, ast::Item*>> bindInst;
  std::unordered_set<ast::ModuleDecl*> instantiated;
  std::unordered_map<ast::ModuleDecl*, Scope*> nested; vector<std::pair<Scope*, ast::Item*>> elabTasks; vector<Scope*> pkgOrder; std::unordered_set<string> libSeen; int defUnit = 0, defPrec = 0; std::map<std::pair<Scope*, Atom>, string> ovrTop;
  struct PendCA { Scope* s; BX* l; BX* r; SrcLoc loc; struct ModPath* mp = nullptr; }; vector<PendCA> pendCA, pendTran;
  struct PendIc { Scope* s; BX* l; BX* r; SrcLoc loc; Symbol* port; BX* alt; }; vector<PendIc> pendIc; bool icNode(PendIc& c);   // -ginterconnect의 포트 버퍼. alt: 버퍼를 만들 수 없을 때 연속 대입으로 쓸 우변
  void outOfBody(Scope* s, const vector<ast::Item*>& items); void fillInst(Scope* s, const vector<ast::ParamArg>* params, SrcLoc l); void elabTask(Scope* s, ast::Item* it); string constFormat(const vector<ast::Expr*>& a, Scope* s); void tran(Scope* s, BX* a, BX* b, BX* ctl, T kind, SrcLoc l, bool port = false);
  explicit Elab(ParseResult& r) : pr(r) {}

  // 계층
  void run(); void collect(ast::ModuleDecl* unitDecl); Scope* mkScope(Scope::K k, Atom name, Scope* parent, Scope* lex, SrcLoc l);
  Scope* package(Atom n, SrcLoc l); void declareItems(Scope* s, const vector<ast::Item*>& items); void declareItem(Scope* s, ast::Item* it); void doGenerate(Scope* s, const vector<ast::Item*>& items); void genConstruct(Scope* s, ast::Item* it, int num);
  Symbol* declare(Scope* s, Symbol::K k, Atom name, SrcLoc l); void declareVar(Scope* s, ast::VarDecl* v, ast::Item* it); void declareFunc(Scope* s, ast::Item* it); void addEnum(Scope* s, ast::TypeSpec* ts);
  void enumsIn(Scope* s, ast::TypeSpec* ts);
  void instantiate(Scope* parent, ast::Item* it); Scope* makeInst(ast::ModuleDecl* m, Atom name, Scope* parent, const vector<ast::ParamArg>* params, SrcLoc l, bool top); void declPorts(Scope* s, ast::ModuleDecl* m); void ifacePort(Scope* s, PortInfo& p, ast::VarDecl* d, size_t idx); ast::Expr* actualFor(Scope* s, size_t idx, bool& given); void blockScopes(Scope* s, ast::Stmt* st, bool aut, FrameInfo* fi); void declLocal(Scope* s, ast::VarDecl* v, bool aut, FrameInfo* fi); void procScopes(Scope* s, const vector<ast::Item*>& items);
  void applyDefparams(Scope* inst); ast::ModuleDecl* findModule(Atom name, SrcLoc l, Scope* s = nullptr); std::map<std::pair<ast::ModuleDecl*, Atom>, ast::ModuleDecl*> nestMods; bool loadLib(Atom n);
  void resolveAll(Scope* s); void connect(Scope* s); void connectPort(Scope* inst, PortInfo& port, ast::Expr* e, bool given); void implicitNets(ast::Expr* e, Scope* s); bool sigRef(BX* b, Signal*& s, u32& leaf, i64& lsb, u32& w, bool& part); void bindBodies(Scope* s); void link(Signal* s, Signal* to, u32 leaf, i64 lsb, u32 w, bool part);
  void scanDrives(Scope* s); void noteDrive(Scope* s, ast::Expr* e); void finishNets(); vector<Signal*> netSigs, caSigs; vector<struct CaNode*> cas; vector<Resolver*> resolvers; void runBinds();
  void portNonAnsi(Scope* s, ast::ModuleDecl* m);

  // 이름과 타입
  Symbol* find(Scope* s, Atom n, bool hier = false, SrcLoc at = {}, bool wantType = false); Symbol* quietFind(Scope* s, Atom n, SrcLoc at); bool lateHit = false; vector<BX*> withIx;   // lateHit: 마지막 find가 뒤에 선언된 이름을 돌려줌. withIx: 바인딩 중인 with 절의 색인
  Symbol* findIn(Scope* s, Atom name); Symbol* findMember(ClassType* c, Atom name); Symbol* findUp(Scope* s, Atom name);
  void resolve(Symbol* s); Type* type(ast::TypeSpec* t, Scope* s, bool allowVoid = false); Type* typeDims(Type* t, const vector<ast::Dim>& d, Scope* s, bool packed); Type* applyDim(Type* t, const ast::Dim& d, Scope* s, bool packed);
  Type* typeOfExprName(ast::Expr* e, Scope* s, bool quiet); Type* structType(ast::TypeSpec* t, Scope* s); Type* enumType(ast::TypeSpec* t, Scope* s); std::map<std::pair<ast::TypeSpec*, Scope*>, Type*> typeCache;
  Symbol* typeSymbol(ast::Expr* e, Scope* s, bool quiet); Symbol* scopedLookup(ast::Expr* e, Scope* s, bool quiet, Scope** outScope = nullptr);
  ClassType* specialize(Symbol* s, const vector<ast::ParamArg>* args, Scope* argScope, SrcLoc l); void layout(ClassType* c); void queueBodies(ClassType* c); void checkOverride(FuncInfo* f, FuncInfo* b); void ifaceConflicts(ClassType* c); vector<Symbol*> fwdTypes, ifaceGen;
  Type* symType(Symbol* s, SrcLoc l); FuncInfo* sig(FuncInfo* f); void compileFn(FuncInfo* f); void need(FuncInfo* f); FuncInfo* findFunc(ClassType* c, Atom n);
  bool isSub(const ClassType* a, const ClassType* b);

  // 식
  BX* bind(ast::Expr* e, Scope* s, Type* want = nullptr); BX* bindName(ast::Expr* e, Scope* s); BX* bindMember(ast::Expr* e, Scope* s); BX* memberOf(BX* b, Atom name, ast::Expr* e, Scope* s); BX* symRef(Symbol* y, SrcLoc l, Scope* from);
  BX* bindIndex(ast::Expr* e, Scope* s); BX* bindCall(ast::Expr* e, Scope* s, Type* want); BX* bindSys(ast::Expr* e, Scope* s); BX* bindMethod(BX* obj, Atom name, ast::Expr* call, Scope* s); BX* callFunc(FuncInfo* f, BX* self, ast::Expr* call, Scope* s, bool isSuper, SrcLoc l, size_t firstArg = 1);
  BX* bindPattern(ast::Expr* e, Scope* s, Type* want); BX* bindNew(ast::Expr* e, Scope* s, Type* want); BX* bindCast(ast::Expr* e, Scope* s); BX* bindStream(ast::Expr* e, Scope* s); BX* bindNumber(ast::Expr* e, bool allowUnbased); BX* bindBin(ast::Expr* e, Scope* s, Type* want); BX* bindUn(ast::Expr* e, Scope* s);
  BX* sel(BX* b, BX* idx, SrcLoc l); BX* partSel(BX* b, i64 lsb, u32 w, SrcLoc l, Type* rt = nullptr); BX* dynSel(BX* b, BX* off, u32 w, SrcLoc l, Type* rt = nullptr);
  BX* conv(BX* b, Type* t, SrcLoc l, bool isCast = false); BX* mk(BO op, Type* t, SrcLoc l, vector<BX*> k = {}); BX* mkConst(Value v, Type* t, SrcLoc l); BX* fold(BX* b); BX* toBool(BX* b);
  BX* assignConv(BX* b, Type* t, SrcLoc l, const char* what = "assignment"); BX* boundInst(Symbol* y, SrcLoc l); BX* enumMethod(BX* b, Atom name, ast::Expr* call, Scope* s); bool isLv(BX* b); BX* bindRandomize(BX* obj, ast::Expr* call, Scope* s); BX* bindArrMethod(BX* o, const string& n, ast::Expr* call, Scope* s); BX* bindStrMethod(BX* o, const string& n, ast::Expr* call, Scope* s);
  BX* bindC(ast::Expr* e, Scope* s, Type* want = nullptr); BX* nameRef(ast::Expr* e, Scope* s); BX* thisRef(Scope* s, SrcLoc l); void checkAccess(bool loc, bool prot, ClassType* own, const string& n, Scope* s, SrcLoc l); BX* plain(BX* b, Scope* s, ast::Expr* e); Scope* ifProto(Type* t); BX* expandLet(Symbol* y, ast::Expr* call, Scope* s); BX* binop(T op, BX* l, BX* r, SrcLoc loc); bool isStrLit(BX* b); struct WRec { u32 l0, l1; i64 lo, hi; SrcLoc loc; }; std::unordered_map<Signal*, vector<WRec>> procW, contW; std::unordered_map<Signal*, SrcLoc> realDrv; bool noThis = false; void noteW(std::unordered_map<Signal*, vector<WRec>>& m, BX* t, SrcLoc l); void checkMixed(); void checkExtern(FuncInfo* f);
  BX* assocKey(BX* i, Type* k, SrcLoc l); void connectConcat(Scope* c, PortInfo& p, ast::Expr* e, SrcLoc l); BX* lvPart(BX* b, u32 off, u32 w, SrcLoc l);
  bool pure(BX* b); BX* freezeIdx(struct CodeGen& g, BX* l, bool all = false); BX* slotTmp(struct CodeGen& g, BX* v); WithInfo* bindWith(ast::Expr* call, Type* el, Type* idxTy, Scope* s); i64 dimInfo(Type* t, int dim, Type*& at); FrameInfo* curFi = nullptr; bool oobMark = false; BX* asgOp(BX* l, T op, BX* r, SrcLoc loc);
  BX* sampledFn(ast::Expr* e, Scope* s, BX* b); Type* preludeType(const string& n, vector<BX*>& k, Scope* s); BX* randMethod(BX* o, const string& n, ast::Expr* call, Scope* s); void randChecks(ClassType* c);   // rand.cpp
  struct ConsProg* bindCons(const vector<ast::ConsItem*>& items, Scope* s); void bindClassCons(ClassType* c, Symbol* y); struct ConsProg* bindWithCons(const vector<ast::Item*>& blocks, ast::Expr* ids, ClassType* c, Scope* s, Signal*& self, SrcLoc l);   // cons.cpp
  BX* bindClkVar(Symbol* y, BX* vif, SrcLoc l); BX* seqMethod(Symbol* y, Atom name, Scope* s, SrcLoc l); BX* aggSlice(BX* b, i64 lo, i64 n, bool dyn, BX* off, SrcLoc l);
  Value constVal(ast::Expr* e, Scope* s, Type* want = nullptr); i64 constInt(ast::Expr* e, Scope* s); Value evalConst(BX* b); vector<BX*> dollar; int constOnly = 0; Atom asgName = nullptr;   // asgName: 대입 패턴 경고에 쓰는 대상 이름
  bool noSpec = false, zeroOk = false; bool quietBind = false; Type* withTy = nullptr;
  Ex* lower(BX* b); Ex* lowerCtx(BX* b, u32 w, bool sg); Ex* lowerBool(BX* b); Ex* lowerTo(BX* b, Type* t); Lx* lowerL(BX* b); Ex* lowerSys(BX* b); Ex* lowerMethod(BX* b); Ex* lowerCall(BX* b); Ex* lowerV(BX* b); Ex* lowerSel(BX* b);
  void deps(BX* b, vector<Dep>& d, bool lhsIdx = false); void depsAst(ast::Stmt* st, Scope* s, vector<Dep>& d);
  int vw(BX* b) { return b->ty->w; }

  Ex* lowerSelf(BX* b); Ex* extend(Ex* e, u32 from, u32 to, bool sg); Ex* sigEx(Signal* s, u32 leaf, Type* t); IdxEv idxEv(BX* b); void fnDecls(FuncInfo* f); void lateDefparam(PendDefparam& d); void portRange(SrcLoc l, Atom n, ast::TypeSpec* ps, const Type* pt, ast::TypeSpec* bs, const Type* bt); int depthOf(Symbol* y); bool depFn = false; vector<FuncInfo*> depSeen;

  vector<struct OutT>* outTargets(BX* v, Type* formal, Ex*& cv); Ex* lowerClk(BX* b); Ex* lowerRandomize(BX* b); void fnDeps(FuncInfo* f, vector<Dep>& d); void clkDeps(BX* b, vector<Dep>& d);

  // 문장
  Code* genProcess(Scope* s, ast::Stmt* st, const char* kind, bool comb); void stmt(CodeGen& g, ast::Stmt* st); void stmts(CodeGen& g, const vector<ast::Stmt*>& v); Instr& emit(CodeGen& g, Op op, SrcLoc l); void assign(CodeGen& g, ast::Expr* l, ast::Expr* r, T op, SrcLoc loc); void assignBX(CodeGen& g, BX* l, BX* r, SrcLoc loc); void nba(CodeGen& g, BX* l, BX* r, SrcLoc loc, ast::Expr* delay);
  EvCtl* evctl(const vector<ast::Expr*>& ev, Scope* s, SrcLoc l); void evExpr(EvCtl* c, ast::Expr* e, Scope* s, ast::Expr* extraIff = nullptr); EvCtl* levelCtl(const vector<BX*>& reads, SrcLoc l, const RWLog* rw = nullptr); void writeDeps(BX* l, vector<Dep>& d); void logWrite(CodeGen& g, BX* l); bool usesFrame(BX* b); vector<EvCtl*> ctls; vector<ProcDef> procs; std::unordered_map<Scope*, Code*> blockCode; Ex* rd(CodeGen& g, BX* b); Ex* rdBool(CodeGen& g, BX* b); int here(CodeGen& g) { return (int)g.c->i.size(); } BX* holdVal(CodeGen& g, BX* r, SrcLoc l); BX* localRef(Symbol* y, SrcLoc l); void body(CodeGen& g, ast::Stmt* st); void delayInstr(CodeGen& g, ast::Expr* e, SrcLoc l); void funcReads(FuncInfo* f); void popTo(CodeGen& g, size_t depth); void blockDecls(CodeGen& g, Scope* s); Symbol* tempVar(CodeGen& g, Type* t); void callStmt(CodeGen& g, ast::Expr* e, bool isVoid); void sysTask(CodeGen& g, ast::Expr* e);
  void loopBody(CodeGen& g, ast::Stmt* body, int contTarget); void foreachStmt(CodeGen& g, ast::Stmt* st); void caseStmt(CodeGen& g, ast::Stmt* st); void forkStmt(CodeGen& g, ast::Stmt* st); void taskCall(CodeGen& g, BX* c, SrcLoc l); void assertStmt(CodeGen& g, ast::Stmt* st); void randSeq(CodeGen& g, ast::Stmt* st); void rsItem(CodeGen& g, ast::Stmt* st); bool rsJump(CodeGen& g, ast::Stmt* st); void rsScopes(Scope* s, ast::Stmt* st, FrameInfo* fi);
  BX* bindTagged(ast::Expr* e, Scope* s, Type* t); BX* patCond(ast::Expr* p, BX* v, Scope* s, T kind, vector<std::pair<ast::Expr*, BX*>>& vars); Symbol* patVar(Scope* sc, ast::Expr* p, Type* t); BX* matchExpr(ast::Expr* e, Scope* s, Scope*& sc); void matchCode(CodeGen& g, ast::Expr* e, BX* v, T kind, Scope* sc, vector<int>& out); void caseMatches(CodeGen& g, ast::Stmt* st);   // pattern.cpp
  Ex* tagCheck(BX* b, Ex* e); Lx* tagCheckL(BX* b, Lx* x); Ex* unionField(BX* b); Lx* unionFieldL(BX* b); Ex* lowerMatch(BX* b);
  BX* clkEvent(BX* b); BX* seqEvent(BX* b, Scope* s); void clkDrive(CodeGen& g, BX* l, BX* r, SrcLoc loc); void streamUnpack(CodeGen& g, Ex* e, Type* t, struct MultiAsg* m, vector<Type*>* tys, u32 n, SrcLoc l); BX* bindLvPattern(ast::Expr* e, Scope* s, Type* t); void deps_log(CodeGen& g, BX* l); void waitCtl(CodeGen& g, ast::Stmt* st, SrcLoc l); void cycleDelay(CodeGen& g, ast::Expr* e, SrcLoc l); void waitOrder(CodeGen& g, ast::Stmt* st); void forceStmt(CodeGen& g, ast::Stmt* st);
  void bindDpi(FuncInfo* f); void ctorPrologue(CodeGen& g, FuncInfo* f); bool isSuperNew(ast::Stmt* st);
  void checkLhs(BX* l, bool nb, CodeGen& g, SrcLoc loc); vector<Symbol*> combWrites;
  Code* initCode(Scope* only); void qTask(CodeGen& g, ast::Expr* e); Ex* lowerSampled(BX* b); Ex* lowerSys2(BX* b); void stdTask(CodeGen& g, ast::Expr* e);
  void contAssign(Scope* s, BX* l, BX* r, vector<ast::Expr*>* delay, T s0, T s1, SrcLoc loc); void gate(Scope* s, ast::Item* it); void udpInst(Scope* s, ast::ModuleDecl* u, ast::Item* it, const ast::InstDecl& d); void lvTargets(BX* l, vector<BX*>& out); struct DelaySpec* delaySpec(vector<ast::Expr*>* d, Scope* s); vector<struct TranLink*> trans;
  void driveNet(BX* target, struct CaNode* ca, u32 off, T s0, T s1, SrcLoc loc);  bool regDriven(BX* b, SrcLoc l);
  void bindAssert(Scope* s, ast::Item* it, CodeGen* g = nullptr); void bindClocking(Symbol* y); void bindSpecify(Scope* s, ast::Item* it);
  std::unordered_map<Symbol*, struct ModPath*> specPorts; struct ModPath* specPort(Scope* c, Symbol* y); void finishSpecify(); void sdfAnnotate(CodeGen& g, ast::Expr* e);   // specify.cpp
  void noteDelayed(Scope* s, ast::Item* sp); void bindTiming(Scope* s, ast::Item* it); void finishTiming();   // tcheck.cpp
  Type* covergroupType(Symbol* y); BX* coverMethod(BX* o, const string& n, ast::Expr* call, Scope* s); BX* newCover(Type* t, ast::Expr* e, Scope* s);
  void err(SrcLoc l, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
};
void rsCodes(const ast::Stmt* st, const std::function<void(ast::Stmt*)>& f); u32 rsOp(const Instr& i, Frame*& f, u32 pc);   // randseq.cpp
bool tyMatch(const Type* a, const Type* b);
bool randBuiltin(Atom n);   // pre/post_randomize, rand_mode, constraint_mode, srandom, get/set_randstate (rand.cpp)
extern Elab* gElab; bool hasMatch(const ast::Expr* e); void unionRead(const Agg* g, u32 n, Value& o); Value unionVal(const Type* t, u32 n, Value&& v);
Type* tyPA(Type* el, i64 l, i64 r, bool sg);
Value* leafValue(Signal* s, u32 leaf);
void rootSig(Signal*& s, u32& leaf, i64& lsb, bool& part);   // alias를 따라 실제 신호와 그 안의 위치로 바꾼다(lower.cpp)
string precStr(int e); void programExit(Scope* s); u64* curRng();
inline ast::Expr* mkIdent(Atom n, SrcLoc l) { ast::Expr* e = new ast::Expr; e->k = ast::EK::Ident; e->name = n; e->loc = l; return e; }
