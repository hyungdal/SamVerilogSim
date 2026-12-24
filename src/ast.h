// 구문 트리. 파서가 만들고 elaborator가 읽기만 한다(인스턴스 사이에 공유).
#pragma once
#include "token.h"

namespace ast {
struct Expr; struct Stmt; struct TypeSpec; struct Item; struct FuncDecl; struct ClassDecl; struct VarDecl; struct PropExpr;

struct Dim {
  enum K : u8 { Range, Size, Unsized, Queue, AssocStar, AssocType } k = Range;   // Size는 타입 이름일 수도 있다(연관 배열)
  Expr* l = nullptr; Expr* r = nullptr; TypeSpec* t = nullptr;
};

struct ParamArg { Atom name = nullptr; Expr* e = nullptr; SrcLoc loc; };   // e가 TypeRef이면 타입 인자. e==null이면 비어 있음

enum class EK : u8 {
  Number, Real, Time, String, Ident, Member, Scope, Index, PartSel, PlusSel, MinusSel,
  Unary, Binary, Cond, Concat, Repl, Stream, Pattern, Call, SysCall, Cast, TypeRef, New, Inside, MinTypMax,
  Range, Dollar, Null, This, Super, IncDec, AssignE, Dist, Tagged, Matches, Empty, Star, EdgeE, Clocked, Default
};
struct Expr {
  EK k; T op = T::Eof; SrcLoc loc; Atom name = nullptr;
  bool post = false, paren = false, escaped = false;
  vector<Expr*> a;                 // 피연산자
  vector<Atom> argNames;           // Call: 이름 붙은 인자(.x(e)), Pattern: 키 없음
  vector<ParamArg>* params = nullptr;   // C#(...) 의 인자
  TypeSpec* ty = nullptr;          // TypeRef, Cast, Stream 크기, Pattern 앞 타입
  Expr* with = nullptr;            // 배열 메서드의 with 절, new[](init)
  vector<Item*>* cons = nullptr;   // randomize() with {...}
  Atom aux = nullptr;              // Number: 크기, Time: 단위
  void* cache = nullptr;
};
// Pattern: a[2i]=키(없으면 null, Default이면 default), a[2i+1]=값. op==T::Star이면 '{n{...}}
// Dist: a[0]=식, 이후 (값/Range, 가중치, op(ColonEq/ColonSlash)) 를 a와 post 로 표현한 하위 Dist 노드
// EdgeE: op=posedge/negedge/edge 또는 Eof, a[0]=식, a[1]=iff

struct EnumItem { Atom name = nullptr; Expr* val = nullptr; Expr* lo = nullptr; Expr* hi = nullptr; SrcLoc loc; };
struct TypeSpec {
  enum K : u8 { Implicit, Builtin, Enum, Struct, Named, VIntf, TypeOf, Interconnect } k = Implicit;
  SrcLoc loc; T kw = T::Eof;                 // Builtin
  int sign = 0;                              // 0 미지정, 1 signed, 2 unsigned
  vector<Dim> packed;
  bool isPacked = false, isUnion = false, tagged = false, soft = false;
  vector<VarDecl*> members;                  // Struct
  TypeSpec* base = nullptr; vector<EnumItem> items;   // Enum
  Expr* name = nullptr;                      // Named: Ident/Scope 경로, TypeOf: 식, VIntf: 인터페이스 이름
  Atom modport = nullptr;
};

enum class Dir : u8 { None, In, Out, InOut, Ref, ConstRef };
struct VarDecl {
  Atom name = nullptr; SrcLoc loc; TypeSpec* type = nullptr; vector<Dim> dims; Expr* init = nullptr;
  T net = T::Eof;                            // wire/tri/... 이면 net
  Dir dir = Dir::None;
  int life = 0;                              // 0 기본, 1 static, 2 automatic
  bool isConst = false, rand = false, randc = false, isStatic = false, isLocal = false, isProt = false, explicitVar = false, isParamPort = false;
  bool isParam = false, isLocalParam = false, isTypeParam = false, isSpec = false; TypeSpec* typeInit = nullptr;   // isSpec: specparam
  bool isGenvar = false;
  T restrict_ = T::Eof;   // type enum/struct/union/class 제한
  vector<Expr*>* netDelay = nullptr; T str0 = T::Eof, str1 = T::Eof;
  bool ansiPort = false; Expr* portExpr = nullptr; bool dirGiven = false, typeGiven = false;
  T vecscal = T::Eof;
};

enum class SK : u8 {
  Null, Block, Fork, If, Case, For, While, DoWhile, Repeat, Forever, Foreach, Break, Continue, Return,
  Assign, NbAssign, Expr, Delay, EventCtl, Wait, WaitFork, WaitOrder, Disable, DisableFork, Trigger, NbTrigger,
  ProcAssign, Deassign, Force, Release, Decl, Assert, Assume, Cover, Expect, ConcurrentAssert, RandCase, RandSequence, CycleDelay, Timing, RsItem
};
struct CaseItem { vector<Expr*> labels; Stmt* body; bool isDefault = false; };
struct Stmt {
  SK k; SrcLoc loc; Atom label = nullptr; bool inLabel = false; T op = T::Eof;    // 대입 연산자, case 종류, join 종류
  Expr *e = nullptr, *e2 = nullptr, *e3 = nullptr;
  Stmt *s1 = nullptr, *s2 = nullptr, *s3 = nullptr;
  vector<Stmt*> body; vector<VarDecl*> decls; vector<Item*> items;   // Block의 선언(typedef, param, import 포함)
  vector<CaseItem> cases; vector<Expr*> list;
  T qual = T::Eof;                      // unique/priority/unique0
  bool deferred = false, final_ = false, inside = false, matches = false, repeatCtl = false;
  Item* item = nullptr;                 // ConcurrentAssert
  void* aux = nullptr;                  // RandSequence: RandSeq. RsItem: RsProd(코드 생성 때 만든다)
};
// Delay: e=지연, s1=본문. EventCtl: list=이벤트 목록(EdgeE), 비어 있으면 @*, s1=본문.
// Assign: e=좌변, e2=우변, op, 지연은 e3(Delay) 또는 list(이벤트) + repeat는 s2 없이 aux

struct Port { Atom name = nullptr; SrcLoc loc; Expr* e = nullptr; VarDecl* d = nullptr; bool explicitName = false; };   // 비ANSI: e만 있음

struct FuncDecl {
  Atom name = nullptr; SrcLoc loc; bool isTask = false; int life = 0;
  TypeSpec* ret = nullptr; vector<VarDecl*> ports; vector<Stmt*> body; vector<VarDecl*> decls; vector<Item*> items;
  bool isVirtual = false, isPure = false, isExtern = false, isStatic = false, isLocal = false, isProt = false, isFinal = false;
  bool proto = false, dpi = false, dpiExport = false; string cname;
  Expr* scope = nullptr;      // class C::f 의 C 또는 interface.task
  ClassDecl* cls = nullptr; bool noParens = false; bool implicitVoid = false; bool overrideInitial = false;
  bool defaultArgs = false;   // new(default)
  FuncDecl* extDef = nullptr; // extern 원형의 클래스 밖 정의
};

struct ConstraintDecl { Atom name = nullptr; SrcLoc loc; bool isStatic = false, isExtern = false, pure = false; vector<Stmt*> dummy; vector<struct ConsItem*> items; Expr* scope = nullptr; bool hasBody = false; };
struct ConsItem {
  enum K : u8 { ExprC, Implies, IfElse, Foreach, Solve, Unique, Block, DisableSoft } k; SrcLoc loc; bool soft = false;
  Expr* e = nullptr; vector<ConsItem*> a, b; vector<Expr*> list, list2;
};

struct ClassDecl {
  Atom name = nullptr; SrcLoc loc; bool isVirtual = false, isInterface = false, isFinal = false; int life = 0;
  vector<VarDecl*> params; TypeSpec* base = nullptr; vector<Expr*> baseArgs; bool hasBaseArgs = false, baseArgsDefault = false;
  vector<TypeSpec*> implements; vector<Item*> items;
};

// ---- 어서션 ----
struct PropExpr {
  enum K : u8 { Bool, SeqDelay, SeqRepeat, SeqAnd, SeqOr, SeqIntersect, Within, Throughout, FirstMatch, Clocked,
    Not, And, Or, Implication, FollowedBy, If, Case, Always, Nexttime, Eventually, Until, Implies, Iff, DisableIff, AcceptOn, Strong, Weak, Instance, Match } k;
  SrcLoc loc; Expr* e = nullptr; vector<PropExpr*> a;
  Expr *lo = nullptr, *hi = nullptr; bool unbounded = false, nonOverlap = false, strong = false, withFlag = false, sync = false, reject = false;
  char rep = 0;    // '*' '=' '>'
  vector<Expr*> events; vector<Expr*> matchItems; vector<std::pair<vector<Expr*>, PropExpr*>> cases;
};
struct PropDecl { Atom name = nullptr; SrcLoc loc; bool isSeq = false; vector<VarDecl*> ports; vector<VarDecl*> locals; PropExpr* body = nullptr; };

struct ClockVar { Dir dir = Dir::None; Atom name = nullptr; Expr* e; T inEdge = T::Eof, outEdge = T::Eof; Expr *inSkew = nullptr, *outSkew = nullptr; SrcLoc loc; };
struct ClockingDecl { Atom name = nullptr; SrcLoc loc; bool isDefault = false, isGlobal = false; vector<Expr*> events; vector<ClockVar> vars;
  T defInEdge = T::Eof, defOutEdge = T::Eof; Expr *defIn = nullptr, *defOut = nullptr; vector<Item*> items; };

struct BinDef { enum K : u8 { Values, Trans, Default, DefaultSeq, Wildcard, SelExpr } k = Values; T kind = T::kw_bins; bool wildcard = false; Atom name = nullptr; SrcLoc loc; bool isArray = false; Expr* arrSize = nullptr;
  vector<Expr*> vals; Expr* with = nullptr; Expr* iff = nullptr; vector<vector<std::tuple<vector<Expr*>, char, Expr*, Expr*>>> trans; Expr* sel = nullptr; };
struct CoverPoint { Atom name = nullptr; SrcLoc loc; Expr* e = nullptr; Expr* iff = nullptr; vector<BinDef> bins; vector<std::pair<Atom, Expr*>> opts; bool isCross = false; vector<Expr*> crossItems; TypeSpec* type = nullptr; };
struct CoverGroup { Atom name = nullptr; SrcLoc loc; vector<VarDecl*> ports; vector<Expr*> events; bool hasEvent = false; vector<CoverPoint*> points; vector<std::pair<Atom, Expr*>> opts; vector<std::pair<Atom, Expr*>> typeOpts;
  FuncDecl* sampleFn = nullptr; Atom extends = nullptr; };

struct PortConn { Atom name = nullptr; Expr* e = nullptr; bool implicit = false; bool star = false; SrcLoc loc; };
struct InstDecl { Atom name = nullptr; SrcLoc loc; vector<Dim> dims; vector<PortConn> conns; };

struct UdpRow { string in, state, out; SrcLoc loc; };
struct GenCaseItem { vector<Expr*> labels; Item* body; };
struct ModuleDecl;

enum class IK : u8 {
  Var, Typedef, FwdTypedef, Func, ContAssign, Always, Initial, Final, Inst, Gate, GenIf, GenFor, GenCase, GenBlock, GenRegion,
  Modport, Import, Export, Defparam, Class, Covergroup, Property, Sequence, Assert, Clocking, Specify, Alias, Let, TimeUnit,
  Bind, ElabTask, Constraint, Module, Null, DisableIff, DefaultClocking, NetType, DpiExport, SpecPath, TimingCheck, Specparam, PulseStyle, Attr
};
struct ModportPort { Dir dir = Dir::None; Atom name = nullptr; Expr* e; bool isImport = false, isExport = false, isClocking = false; SrcLoc loc; FuncDecl* proto = nullptr; };
struct Item {
  IK k; SrcLoc loc; Atom name = nullptr;
  VarDecl* var = nullptr; TypeSpec* type = nullptr; vector<Dim> dims; FuncDecl* fn = nullptr;
  vector<std::pair<Expr*, Expr*>> assigns; vector<Expr*>* delay = nullptr; T str0 = T::Eof, str1 = T::Eof;    // ContAssign, Defparam
  T kw = T::Eof; Stmt* body = nullptr;                                       // Always/Initial, Gate 종류
  Expr* target = nullptr; vector<ParamArg> params; vector<InstDecl> insts;   // Inst: name=모듈 이름
  Expr* cond = nullptr; Item *then_ = nullptr, *else_ = nullptr; vector<Item*> items; vector<GenCaseItem> cases;   // generate
  VarDecl* genvar = nullptr; Expr *init = nullptr, *step = nullptr; bool genvarDecl = false;
  bool named = false;         // GenBlock 이름이 명시됨
  vector<ModportPort> mports;
  Atom pkg = nullptr;         // Import: pkg::name (name null이면 *)
  ClassDecl* cls = nullptr; CoverGroup* cg = nullptr; PropDecl* prop = nullptr; ClockingDecl* clk = nullptr; ConstraintDecl* cons = nullptr;
  PropExpr* pexpr = nullptr; Stmt *pass = nullptr, *fail = nullptr;          // Assert
  ModuleDecl* mod = nullptr; vector<Expr*> list, list2; string str; vector<VarDecl*> ports;
  int genIndex = 0;           // 이름 없는 generate 블록 번호
  Atom label = nullptr;
};

struct ModuleDecl {
  enum K : u8 { Module, Interface, Program, Package, Primitive, Checker, CompUnit, Config } kind = Module;
  Atom name = nullptr; SrcLoc loc; int life = 0; bool isMacro = false, isExtern = false, cell = false; ModuleDecl* cu = nullptr;
  vector<VarDecl*> params; bool hasParamPorts = false; vector<Port> ports; bool ansi = false, portStar = false;
  vector<Item*> items; vector<Item*> headerImports;
  int unitExp = 0, precExp = 0; bool hasTimescale = false; T defaultNet = T::kw_wire; bool noDefaultNet = false; T unconnDrive = T::Eof;
  // UDP
  bool udpSeq = false; vector<UdpRow> rows; int udpInit = -1; bool udpHasInit = false;
  bool isTop = false; int instCount = 0; ModuleDecl* outer = nullptr; bool fromLib = false; std::unordered_set<Atom> refs;   // refs: 패키지 안에 나온 이름(export *::* 용)
};
}  // namespace ast

struct ParseResult { ast::ModuleDecl* unit; vector<ast::ModuleDecl*> modules, units; };   // unit: $unit 범위
void parseTokens(vector<Token> toks, ParseResult& res, bool fromLib);
void parseStd(ParseResult& res);   // 내장 package std
