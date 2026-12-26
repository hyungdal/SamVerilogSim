// 제약 풀이기 (IEEE 1800-2017 18.5, 18.7)
// 제약 블록은 컴파일할 때 BX로 바인딩해 두고(ConsProg), randomize()가 부르면 그때의 상태로 푼다.
//  - 난수 변수에 의존하지 않는 식은 시뮬레이터의 식 계산으로 값을 구해 상수로 쓴다(함수 호출, 실수, 문자열도 된다).
//  - 의존하는 식만 lower.cpp와 같은 폭·부호 규칙으로 비트 단위 논리식으로 펴서 SAT 풀이기(sat.cpp)에 넣는다.
//  - 난수 변수는 저장된 자리(Value*)로 알아본다. 좌변으로 내린 식(Lx)이 가리키는 자리가 난수 변수면 그 SAT 변수를 쓴다.
//  - 값은 변수마다 고른다: 형의 범위에서 고른 후보가 제약에 맞는지 SAT으로 묻고, 안 맞으면 가능한 최소·최대 사이에서 다시 고른다.
#include <deque>
#include "cons.h"
#include "sat.h"
#include <queue>
using namespace ast;

struct FDim { Signal* var = nullptr; BX* arr = nullptr; const Type* ty = nullptr; };   // foreach의 차원 하나: 반복 변수(건너뛴 차원은 null), 그 차원의 배열 식과 형
struct DItem { BX* in = nullptr; BX* wt = nullptr; BX *lo = nullptr, *hi = nullptr; bool per = true, range = false, dflt = false; };   // dist의 항목 하나: in은 "식 inside {항목}"(default면 null), wt는 가중치(없으면 1), per: `:=`(값마다), range면 lo~hi(null이면 $)
struct CItem { ConsItem::K k; SrcLoc loc; BX* e = nullptr; vector<CItem*> a, b; vector<FDim> dims; vector<BX*> list, list2; bool soft = false; vector<DItem> dist; };   // dims: foreach, list: unique와 solve(앞), list2: solve(뒤), dist: e dist {…}
struct ConsProg { vector<CItem*> items; FrameInfo* fi = nullptr; std::map<std::tuple<BX*, u32, int>, Ex*> ex; std::unordered_map<BX*, Lx*> lx; };   // ex, lx: 처음 쓸 때 내린 식

// ---------------------------------------------------------------- 바인딩
static bool hasCaseEq(const Expr* e) {   // 함수 인자 밖에 쓴 ===, !==
  if (!e || e->k == EK::Call || e->k == EK::SysCall) return false; if (e->k == EK::Binary && (e->op == T::CaseEq || e->op == T::CaseNe)) return true;
  for (const Expr* k : e->a) if (hasCaseEq(k)) return true; return false;
}
static Scope* subScope(Scope* s) { Scope* w = new Scope; w->ref = 1; w->otype = OT_SCOPE; w->k = Scope::Block; w->lex = s; w->mod = s->mod; w->parent = s; w->unitExp = s->unitExp; w->precExp = s->precExp; return w; }
static BX* hiddenVar(Elab* E, Scope* sc, Atom name, Type* ty, SrcLoc l, Signal*& sig) {   // 제약을 펼 때 값을 넣어 주는 변수(foreach의 반복 변수, with 절의 객체)
  sig = new Signal; sig->ty = ty; sig->v = defVal(ty);
  Symbol* y = new Symbol; y->k = Symbol::Var; y->name = name; y->state = 2; y->sc = sc; y->ty = ty; y->sig = sig; BX* a = E->mk(BO::Sig, ty, l); a->sig = sig; a->sym = y; y->alias = a; sc->syms[name] = y; return a;
}
static const Symbol* randcIn(const BX* b) {   // 식에 쓰인 randc 변수
  if (!b) return nullptr; if ((b->op == BO::Prop || b->op == BO::Sig) && b->sym && b->sym->vd && b->sym->vd->randc) return b->sym;
  for (const BX* k : b->k) if (const Symbol* y = randcIn(k)) return y; return nullptr;
}
static void noRandc(Elab* E, const BX* b, SrcLoc l, const char* what) { if (const Symbol* y = randcIn(b)) { E->err(l, "randc variable '%s' cannot be used in %s", y->name->c_str(), what); throw CompileError{}; } }
static void noOutArgs(Elab* E, const BX* b) {   // 18.5.12: 제약에 쓰는 함수는 output, inout, ref 인자를 가질 수 없다(const ref는 된다)
  if (!b) return;
  if (b->op == BO::Call && b->fn) for (auto& a : b->fn->args) if (a.dir == Dir::Out || a.dir == Dir::InOut || a.dir == Dir::Ref) { E->err(b->loc, "function '%s' cannot be called in a constraint: it has an output, inout or ref argument", b->fn->name->c_str()); throw CompileError{}; }
  for (const BX* k : b->k) noOutArgs(E, k);
  if (b->op == BO::Method && b->aux) noOutArgs(E, ((WithInfo*)b->aux)->e);
}
static BX* consExpr(Elab* E, Expr* e, Scope* s) {
  if (e->k == EK::Dist) {   // 조건 자리의 dist(문법 밖): 목록에 있는 값인지만 본다
    warnAt(e->loc, "'dist' used as a condition is treated as 'inside' (its weights are ignored)");
    Expr* in = new Expr; in->k = EK::Inside; in->loc = e->loc; in->a.push_back(e->a[0]); for (size_t i = 1; i < e->a.size(); i++) if (e->a[i]->a[0]->k != EK::Default) in->a.push_back(e->a[i]->a[0]); e = in; }
  if (hasCaseEq(e)) { E->err(e->loc, "'===' and '!==' cannot be used in a constraint"); throw CompileError{}; }   // 18.3
  BX* b = E->bind(e, s); noOutArgs(E, b); return E->toBool(b);
}
static void bindItems(Elab* E, const vector<ConsItem*>& in, Scope* s, vector<CItem*>& out) {
  for (ConsItem* c : in) {

    switch (c->k) {
      case ConsItem::Block: bindItems(E, c->a, s, out); continue;
      case ConsItem::Foreach: {   // 18.5.8.1: 풀 때 원소마다 본문을 편다. 반복 변수는 그때 값을 넣는 숨은 변수다
        auto* it = new CItem; it->k = c->k; it->loc = c->loc; it->e = E->bind(c->e, s); Scope* sc = subScope(s); BX* cur = it->e; Type* t = cur->ty;
        for (Expr* v : c->list) {
          if (!t || !(t->array() || t->k == Type::PArray || (t->bits() && t->w > 1))) { E->err(c->loc, t == it->e->ty ? "foreach needs an array" : "too many loop variables in foreach"); throw CompileError{}; }
          FDim d; d.ty = t; d.arr = cur; bool dyn = t->k == Type::Dyn || t->k == Type::Queue || t->k == Type::Assoc;
          if (v && dyn && !cur) { E->err(c->loc, "a skipped foreach dimension must be followed by fixed-size dimensions"); throw CompileError{}; }
          if (v) {
            Type* vt = tyInt; if (t->k == Type::Assoc) { if (!t->key) { E->err(c->loc, "foreach needs a typed index for associative arrays"); throw CompileError{}; } vt = t->key; }
            BX* iv = hiddenVar(E, sc, v->name, vt, v->loc, d.var); cur = cur ? E->sel(cur, iv, c->loc) : nullptr; }
          else cur = nullptr;
          t = t->array() || t->k == Type::PArray ? t->el : nullptr; it->dims.push_back(d); }
        bindItems(E, c->a, sc, it->a); out.push_back(it); continue; }
      case ConsItem::Unique: {   // 18.5.5
        auto* it = new CItem; it->k = c->k; it->loc = c->loc;
        for (Expr* x : c->list) {
          BX* b = E->bind(x, s); const Type* t = b->ty; while (t->array()) t = t->el; if (!t->bits()) { E->err(x->loc, "the members of a 'unique' constraint must be integral variables or arrays of them"); throw CompileError{}; }
          const BX* r = b; while (r->op == BO::Elem || r->op == BO::Field || r->op == BO::Sel || r->op == BO::Slice) r = r->k[0];
          if (r->sym && r->sym->vd && r->sym->vd->randc) { E->err(x->loc, "randc variable '%s' cannot be used in a 'unique' constraint", r->sym->name->c_str()); throw CompileError{}; }
          it->list.push_back(b); }
        out.push_back(it); continue; }
      case ConsItem::DisableSoft: {   // 18.5.14.2
        auto* it = new CItem; it->k = c->k; it->loc = c->loc; it->e = E->bind(c->e, s);
        if (!E->isLv(it->e)) { E->err(c->loc, "'disable soft' needs a random variable"); throw CompileError{}; } noRandc(E, it->e, c->loc, "'disable soft'"); out.push_back(it); continue; }
      case ConsItem::Solve: {   // 18.5.10: randc는 늘 먼저 풀리므로 쓸 수 없다
        auto* it = new CItem; it->k = c->k; it->loc = c->loc;
        for (int side = 0; side < 2; side++) for (Expr* x : side ? c->list2 : c->list) {
          BX* b = E->bind(x, s); if (!E->isLv(b)) { E->err(x->loc, "'solve ... before' needs random variables"); throw CompileError{}; } noRandc(E, b, x->loc, "'solve ... before'");
          const Type* t = b->ty; while (t->array()) t = t->el; if (!t->bits()) { E->err(x->loc, "the variables of 'solve ... before' must be integral or arrays of integral values"); throw CompileError{}; }
          (side ? it->list2 : it->list).push_back(b); }
        out.push_back(it); continue; }
      default: break; }
    auto* it = new CItem; it->k = c->k; it->loc = c->loc; it->soft = c->soft;
    if (c->k == ConsItem::ExprC && c->e->k == EK::Dist) {   // 18.5.4: 항목마다 "식 inside {항목}"과 가중치를 둔다
      Expr* d = c->e; it->e = E->bind(d->a[0], s); noOutArgs(E, it->e); if (!it->e->ty->bits()) { E->err(d->loc, "'dist' needs an integral expression"); throw CompileError{}; } noRandc(E, it->e, d->loc, "a 'dist' constraint");
      Expr* all = new Expr; all->k = EK::Inside; all->loc = d->loc; all->a.push_back(d->a[0]); bool dflt = false;
      for (size_t i = 1; i < d->a.size(); i++) {
        Expr *x = d->a[i], *v = x->a[0]; DItem di; di.per = x->op != T::ColonSlash;
        if (x->a[1]) { di.wt = E->bind(x->a[1], s); if (!di.wt->ty->bits()) { E->err(x->loc, "the weight of a 'dist' item must be integral"); throw CompileError{}; } }
        if (v->k == EK::Default) { if (dflt) { E->err(x->loc, "'dist' has more than one default item"); throw CompileError{}; } if (di.per && x->a[1]) { E->err(x->loc, "the default item of 'dist' needs a ':/' weight"); throw CompileError{}; } dflt = di.dflt = true; it->dist.push_back(di); continue; }
        Expr* in = new Expr; in->k = EK::Inside; in->loc = x->loc; in->a = {d->a[0], v}; di.in = consExpr(E, in, s); all->a.push_back(v);
        if (v->k == EK::Range) { di.range = true; if (v->a[0]->k != EK::Dollar) di.lo = E->bind(v->a[0], s); if (v->a[1]->k != EK::Dollar) di.hi = E->bind(v->a[1], s); }
        it->dist.push_back(di); }
      for (DItem& di : it->dist) if (!di.in) di.in = all->a.size() > 1 ? consExpr(E, all, s) : nullptr;   // default: 다른 어느 항목에도 없는 값
      out.push_back(it); continue; }
    it->e = consExpr(E, c->e, s); if (it->soft) noRandc(E, it->e, c->loc, "a 'soft' constraint");   // 18.5.14
    bindItems(E, c->a, s, it->a); bindItems(E, c->b, s, it->b); out.push_back(it); }
}
ConsProg* Elab::bindCons(const vector<ConsItem*>& items, Scope* s) { auto* p = new ConsProg; bindItems(this, items, s, p->items); return p; }

static std::map<std::pair<ClassType*, Atom>, ConsProg*> gClassCons;
ConsProg* classCons(ClassType* c, Atom name) { auto it = gClassCons.find({c, name}); return it == gClassCons.end() ? nullptr : it->second; }
ConsProg* consAt(const ConsProg* p, FrameInfo* fi) { auto* q = new ConsProg; q->items = p->items; q->fi = fi; return q; }
void Elab::bindClassCons(ClassType* c, Symbol* y) {   // 클래스 스코프에서 바인딩한다: 이름은 this의 멤버다
  ConstraintDecl* d = y->item->cons; if (!d->hasBody || d->items.empty()) return;
  try { ConsProg* p = bindCons(d->items, c->scope); p->fi = new FrameInfo; gClassCons[{c, y->name}] = p; } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; }
}

// randomize() with의 이름 찾기 (18.7): 이름은 먼저 난수화하는 객체의 클래스에서 찾고, 없으면 호출한 곳에서 찾는다.
// with (이름 목록)이 있으면 목록의 이름만 클래스에서 찾는다. local::은 늘 호출한 곳이다.
// 클래스에서 찾을 이름 x를 미리 `객체.x`로 바꿔 둔다. 객체는 숨은 변수(self)에 담아 둔다.
namespace {
struct WithRw {
  Elab* E; ClassType* c; Expr* ids; Atom self; vector<Atom> hide = {};
  bool member(Atom n) {
    for (Atom h : hide) if (h == n) return false;
    if (!c) return false;
    if (ids) { bool in = false; for (Expr* i : ids->a) in = in || (i && i->name == n); if (!in) return false; }
    return E->findMember(c, n) != nullptr; }
  Expr* rw(Expr* e) {
    if (!e) return e;
    switch (e->k) {
      case EK::Number: case EK::Real: case EK::Time: case EK::String: case EK::TypeRef: case EK::Null: case EK::Dollar: case EK::Default: case EK::Empty: case EK::Star: case EK::Super: return e;
      case EK::This: return c ? mkIdent(self, e->loc) : e;
      case EK::Ident: { if (!member(e->name)) return e; Expr* m = new Expr(*e); m->k = EK::Member; m->a = {mkIdent(self, e->loc)}; m->cache = nullptr; m->paren = false; return m; }
      case EK::Scope: if (e->a.size() == 1 && e->a[0] && e->a[0]->k == EK::Ident && *e->a[0]->name == "local") return mkIdent(e->name, e->loc); return e;
      default: break; }
    Expr* n = new Expr(*e); n->cache = nullptr;
    if (e->k == EK::Pattern) { for (size_t i = 1; i < n->a.size(); i += 2) n->a[i] = rw(n->a[i]); return n; }   // 키는 이름이 아니다
    if (e->k == EK::Call && e->with && !e->cons) {   // 배열 메서드의 with: 반복 변수는 클래스의 이름을 가린다
      static const Atom aItem = intern("item"); bool named = e->a.size() > 1 && e->a[1] && e->a[1]->k == EK::Ident; size_t mark = hide.size();
      n->a[0] = rw(e->a[0]); for (size_t i = named ? 2 : 1; i < n->a.size(); i++) n->a[i] = rw(n->a[i]);
      hide.push_back(named ? e->a[1]->name : aItem); n->with = rw(e->with); hide.resize(mark); return n; }
    for (size_t i = 0; i < n->a.size(); i++) n->a[i] = rw(n->a[i]);
    return n; }
  ConsItem* item(ConsItem* c) {
    auto* n = new ConsItem(*c); n->e = rw(c->e); size_t mark = hide.size();
    if (c->k == ConsItem::Foreach) { for (Expr* v : c->list) if (v) hide.push_back(v->name); } else { for (Expr*& x : n->list) x = rw(x); for (Expr*& x : n->list2) x = rw(x); }
    for (ConsItem*& x : n->a) x = item(x); for (ConsItem*& x : n->b) x = item(x); hide.resize(mark); return n; }
};
}
ConsProg* Elab::bindWithCons(const vector<Item*>& blocks, Expr* ids, ClassType* c, Scope* s, Signal*& self, SrcLoc l) {
  vector<ConsItem*> items; for (Item* it : blocks) for (ConsItem* ci : it->cons->items) items.push_back(ci);
  static const Atom aSelf = intern("$randomize");
  if (!c) { WithRw rw{this, nullptr, nullptr, aSelf}; for (ConsItem*& ci : items) ci = rw.item(ci); return bindCons(items, s); }   // std::randomize(): 모두 호출한 곳의 이름이다 (18.12.1). local::만 떼어 낸다
  Scope* w = subScope(s); hiddenVar(this, w, aSelf, c->ty, l, self);
  WithRw rw{this, c, ids, aSelf}; for (ConsItem*& ci : items) ci = rw.item(ci);
  return bindCons(items, w);
}

// ---------------------------------------------------------------- 비트 단위 식
namespace {
typedef int Lit; const Lit LT = Sat::True, LF = Sat::False;
struct BV { vector<Lit> b; Lit x = LF; };   // b[0]이 LSB. x: 값에 x나 z가 있다(이 값을 쓴 제약은 성립하지 않는다)
struct B3 { Lit t, f; };                    // 분명히 참, 분명히 거짓. 둘 다 아니면 x
template <class F> static void eachElem(Agg* g, F&& f) { if (g->k == Agg::Assoc) { for (auto& e : *g->m) f(e.second); } else for (size_t i = 0; i < g->size(); i++) f(g->at(i)); }   // 집합체의 원소마다
struct Unsup { SrcLoc loc; const char* what; };   // 아직 풀지 못하는 식
struct Defer {};                                  // 크기가 아직 정해지지 않은 배열의 원소를 본 제약: 크기를 정한 다음 번에 편다
struct Wait { size_t from; };                                 // 난수 인자의 함수 호출이 있는 제약: 인자의 변수(CS::waits)를 먼저 정한 다음 번에 편다 (18.5.12)
struct Pl { Lit g; Value* v; i64 lsb; u32 w; bool part; };   // 좌변이 가리킬 수 있는 자리 하나와 그 조건
static bool isSize(const BX* b) { return b->op == BO::Method && b->name && *b->name == "size" && b->k.size() == 1 && (b->k[0]->ty->k == Type::Dyn || b->k[0]->ty->k == Type::Queue); }
struct SoftNull { bool sv = gSoft, mk = gNoMake; SoftNull() { gSoft = gNoMake = true; } ~SoftNull() { gSoft = sv; gNoMake = mk; } };   // null 접근을 예외로 받고, 연관 배열의 없는 원소를 만들지 않는다

struct Gates {   // 같은 게이트를 다시 만들지 않기 위한 표: (종류, 입력 둘) → 출력. 열린 주소법
  vector<u64> k; vector<Lit> v; size_t used = 0;
  void clear() { if (k.size() > 4096 && used * 16 < k.size()) { k.assign(4096, 0); v.assign(4096, 0); } else std::fill(k.begin(), k.end(), 0); used = 0; }
  Lit* slot(u64 key) {   // 있으면 그 자리, 없으면 빈 자리(*slot == -1)를 잡아 준다
    if (used * 2 >= k.size()) { vector<u64> ok; vector<Lit> ov; ok.swap(k); ov.swap(v); k.assign(std::max<size_t>(4096, ok.size() * 2), 0); v.assign(k.size(), 0); for (size_t i = 0; i < ok.size(); i++) if (ok[i]) { size_t j = (ok[i] * 0x9e3779b97f4a7c15ull) >> 20 & (k.size() - 1); while (k[j]) j = (j + 1) & (k.size() - 1); k[j] = ok[i]; v[j] = ov[i]; } }
    size_t j = (key * 0x9e3779b97f4a7c15ull) >> 20 & (k.size() - 1); while (k[j] && k[j] != key) j = (j + 1) & (k.size() - 1);
    if (!k[j]) { k[j] = key; v[j] = -1; used++; } return &v[j]; }
};
struct Work { Sat sat{1}; Gates gh; };   // 풀이기와 표는 randomize()마다 새로 만들지 않고 돌려 쓴다
static vector<Work*> gWork;
// 펼친 논리식 다시 쓰기: 같은 제약 블록들을 같은 단계에서 편 지난번의 기록(Sat::Tape). 열쇠는 맞을 법한 기록을 찾는 데만 쓰고, 다시 써도 되는지는 풀이기가 절의 순서를 하나하나 견줘서 정한다
struct Memo { vector<u64> key; Sat::Tape tape; u64 stamp = 0; };
static vector<Memo*> gMemo; static u64 gMemoClock = 0;
static bool memoOn() { static const bool on = !getenv("VSIM_CONS_NOMEMO"); return on; }   // 끄고 돌린 결과와 견줄 때 쓴다(결과는 같아야 한다)
static Memo* memoFor(const vector<ConsUse>& uses, int pass, const vector<SolveVar>& vars, const vector<SolveArr>& arrs) {
  if (!memoOn()) return nullptr;
  vector<u64> key; for (const ConsUse& u : uses) key.push_back((u64)(uintptr_t)u.p); u64 pre = 0, fx = 0; for (const SolveVar& v : vars) pre += v.pre; for (const SolveArr& a : arrs) fx += a.fixed;
  key.push_back((u64)pass); key.push_back(pre); key.push_back(fx);
  for (Memo* m : gMemo) if (m->key == key) { m->stamp = ++gMemoClock; return m; }
  Memo* m = new Memo; m->key.swap(key); m->stamp = ++gMemoClock; gMemo.push_back(m); return m;
}
static void memoTrim(Memo* cur) {   // 기록은 16개, 모두 합쳐 256MB까지 둔다. 넘으면 오래 안 쓴 것부터 버린다(지금 것이 혼자 넘으면 그것도)
  const size_t maxN = 16, maxBytes = (size_t)256 << 20;
  for (;;) {
    size_t total = 0; Memo* old = nullptr; for (Memo* m : gMemo) { total += m->tape.bytes(); if (m != cur && (!old || m->stamp < old->stamp)) old = m; }
    if (gMemo.size() <= maxN && total <= maxBytes) return; if (!old) old = cur;
    gMemo.erase(std::find(gMemo.begin(), gMemo.end(), old)); delete old; if (old == cur) return; }
}

struct CS {
  Work* wk; Sat& sat; Gates& gh; vector<SolveVar>& vars; vector<SolveArr>& arrs; u64* rng; std::unordered_map<const Value*, vector<int>> at; std::unordered_map<const Value*, bool> aggHas;
  std::unordered_map<const Value*, int> arrAt; std::unordered_map<const Signal*, Pl> alias;   // arrAt: 크기를 아직 정하지 않은 난수 배열. alias: 배열 메서드의 with 절에서 item이 가리키는 원소
  ConsProg* p = nullptr; Frame* f = nullptr; bool sawX = false, redo = false;
  // soft와 disable soft (18.5.14): 펴는 동안 모아 두고 우선순위가 높은 것부터 지킬 수 있으면 지킨다. grp: 0은 with 절, 그 뒤는 객체의 순서(작을수록 높다). 같은 grp에서는 뒤에 나온 것(seq가 큰 것)이 높다
  struct SoftC { Lit l; int grp; u32 seq; bool dis; vector<const SolveVar*> vs; };   // dis: disable soft(vs가 그 변수). 아니면 vs는 제약이 쓴 난수 변수
  vector<SoftC> softs; vector<Lit> esc; int grp = 0; u32 seq = 0; vector<const SolveVar*>* trace = nullptr;   // esc: 지금 펴는 자리를 감싼 조건들("이 중 하나라도 참이면 안쪽 제약은 묻지 않는다")
  struct DistC { vector<Lit> m; vector<double> w; }; vector<DistC> dists;   // dist (18.5.4): 항목마다 "식이 그 항목에 든다"와 가중치
  vector<std::pair<vector<SolveVar*>, vector<SolveVar*>>> befores; SrcLoc bloc{};      // solve a before b (18.5.10)
  static Work* take() { if (gWork.empty()) return new Work; Work* w = gWork.back(); gWork.pop_back(); return w; }
  CS(vector<SolveVar>& v, vector<SolveArr>& ar, u64* r) : wk(take()), sat(wk->sat), gh(wk->gh), vars(v), arrs(ar), rng(r) {
    sat.reset(seed(r)); gh.clear(); for (size_t i = 0; i < v.size(); i++) { v[i].bits.clear(); if (v[i].pre) continue; v[i].solved = v[i].newCyc = false; at[v[i].at].push_back((int)i); }
    for (size_t i = 0; i < ar.size(); i++) { ar[i].sz.bits.clear(); ar[i].seen = ar[i].sized = false; if (!ar[i].fixed) arrAt[ar[i].at] = (int)i; } }
  ~CS() { gWork.push_back(wk); }
  static u64 seed(u64* r) { u64 h = rngNext(r); return h << 32 | rngNext(r); }
  u64 rnd64() { return seed(rng); }
  double rnd01() { return (double)(rnd64() >> 11) / 9007199254740992.0; }   // [0, 1)

  // ---- 게이트(상수는 접는다)
  Lit And(Lit a, Lit b) {
    if (a > b) std::swap(a, b); if (a == LF || (a ^ 1) == b) return LF; if (a == LT || a == b) return b;
    Lit* h = gh.slot((u64)a << 32 | (u32)b); if (*h >= 0) return *h;
    Lit o = *h = sat.newVar(false); sat.add({o ^ 1, a}); sat.add({o ^ 1, b}); sat.add({o, a ^ 1, b ^ 1}); return o; }
  Lit Or(Lit a, Lit b) { return And(a ^ 1, b ^ 1) ^ 1; }
  Lit Xor(Lit a, Lit b) {
    int flip = (a ^ b) & 1; a &= ~1; b &= ~1; if (a > b) std::swap(a, b); if (a == b) return LF ^ flip; if (a == LT) return b ^ 1 ^ flip;
    Lit* h = gh.slot(1ull << 63 | (u64)a << 32 | (u32)b); if (*h >= 0) return *h ^ flip;
    Lit o = *h = sat.newVar(false); sat.add({o ^ 1, a, b}); sat.add({o ^ 1, a ^ 1, b ^ 1}); sat.add({o, a ^ 1, b}); sat.add({o, a, b ^ 1}); return o ^ flip; }
  Lit Maj(Lit a, Lit b, Lit c) {   // 셋 가운데 둘 이상이 참(덧셈의 올림, 견주기의 한 자리). 변수 하나로 만든다. 같은 입력을 다시 쓰는 곳이 없어 gh에 넣지 않는다
    if (a > b) std::swap(a, b); if (b > c) std::swap(b, c); if (a > b) std::swap(a, b);
    if (a == LT) return Or(b, c); if (a == LF) return And(b, c); if (a == b || b == c) return b; if ((a ^ 1) == b) return c; if ((b ^ 1) == c) return a;
    Lit o = sat.newVar(false); for (auto [p, q] : {std::pair{a, b}, std::pair{a, c}, std::pair{b, c}}) { sat.add({o ^ 1, p, q}); sat.add({o, p ^ 1, q ^ 1}); } return o; }
  Lit Mux(Lit s, Lit t, Lit e) { if (s == LT || t == e) return t; if (s == LF) return e; return Or(And(s, t), And(s ^ 1, e)); }
  typedef vector<Lit> Vec;
  static Vec constv(u64 c, size_t w) { Vec r(w); for (size_t k = 0; k < w; k++) r[k] = k < 64 && (c >> k & 1) ? LT : LF; return r; }   // 상수 c의 w비트
  Vec muxv(Lit s, const Vec& t, const Vec& e) { Vec r(t.size()); for (size_t i = 0; i < r.size(); i++) r[i] = Mux(s, t[i], e[i]); return r; }
  // 두 난수 값을 더하는 회로의 출력(곱셈, 나눗셈, 뺄셈, 합의 트리도 덧셈으로 만든다). 이런 회로가 든 묶음은 값의 확인을 미루지 않는다(sample의 hardScope):
  // "x + y == z, z > 180"에서 x의 후보가 막다른 값인지는 전파만으로 드러나지 않는다. 견주기, 같음, 비트 연산, 상수를 더한 값은 한쪽이 정해지면 전파로 따라 나온다
  vector<Lit> tough;
  void addTough(const Vec& a, const Vec& b, const Vec& s) { auto open = [](const Vec& v) { for (Lit l : v) if (l > 1) return true; return false; }; if (open(a) && open(b)) for (Lit l : s) if (l > 1) { tough.push_back(l); break; } }
  Vec addv(const Vec& a, const Vec& b, Lit c, Vec* cin = nullptr) { Vec s(a.size()); if (cin) cin->resize(a.size()); for (size_t i = 0; i < a.size(); i++) { if (cin) (*cin)[i] = c; Lit x = Xor(a[i], b[i]); s[i] = Xor(x, c); c = Or(And(a[i], b[i]), And(x, c)); } addTough(a, b, s); return s; }
  static Vec notv(Vec a) { for (Lit& l : a) l ^= 1; return a; }
  Vec negv(const Vec& a) { return addv(notv(a), Vec(a.size(), LF), LT); }
  Vec mulv(const Vec& a, const Vec& b) {   // 상수 비트가 많은 쪽으로 곱한다
    auto consts = [](const Vec& v) { size_t n = 0; for (Lit l : v) n += l <= 1; return n; }; const Vec *x = &a, *y = &b; if (consts(a) > consts(b)) std::swap(x, y);
    size_t W = a.size(); Vec acc(W, LF);
    for (size_t i = 0; i < W; i++) { if ((*y)[i] == LF) continue; Vec pp(W, LF); for (size_t j = i; j < W; j++) pp[j] = And((*x)[j - i], (*y)[i]); acc = addv(acc, pp, LF); }
    return acc; }
  Lit orv(const Vec& a) { Lit r = LF; for (Lit l : a) r = Or(r, l); return r; }
  Lit andv(const Vec& a) { Lit r = LT; for (Lit l : a) r = And(r, l); return r; }
  Lit xorv(const Vec& a) { Lit r = LF; for (Lit l : a) r = Xor(r, l); return r; }
  Lit eqv(const Vec& a, const Vec& b) { Lit r = LT; for (size_t i = 0; i < a.size(); i++) r = And(r, Xor(a[i], b[i]) ^ 1); return r; }
  struct Cmp { Vec a, b; bool sg; Lit o; }; vector<Cmp> cmps;   // 제약에 나온 견주기 a < b와 그 결과(orderGraph가 읽는다). 확인을 미루는 호출에서만 모은다
  Lit ltc(const Vec& a, const Vec& b, bool sg) { Lit o = ltv(a, b, sg); if (lazy && !a.empty() && a.size() <= 64) cmps.push_back({a, b, sg, o}); return o; }
  // 부호 없는 x <= u(u는 상수)의 리터럴 o. 보조 변수 없이 양쪽을 절로 건다: o면 u의 비트가 0인 자리마다 "그 위에서 u가 1인 자리가 x도 모두 1이면 이 비트는 0"(x <= u),
  // ~o면 u + 1의 비트가 1인 자리마다 "그 위에서 u + 1이 0인 자리가 x도 모두 0이면 이 비트는 1"(x >= u + 1). 윗자리부터 정하면 어느 쪽으로 굳든 전파만으로 한계가 나온다
  // 자리마다 올려 보내는 ltv의 사슬은 결과가 굳어도 x가 정해질 때까지 열려 있다: 범위 제약 하나에 원소마다 변수 100개쯤이 묶음에 남았다
  Lit leK(const Vec& x, const Vec& u) {
    const size_t W = x.size(); Vec v = u; bool full = true; for (size_t k = 0; k < W && full; k++) { full = v[k] == LT; v[k] ^= 1; }   // v = u + 1. u가 모두 1이면 늘 참이다
    if (full) return LT;
    // x의 가장 큰 값과 작은 값(윗자리부터 비트마다 1이나 0이 되게 정한다. 같은 리터럴이 되풀이되면 먼저 정한 값을 따른다: 부호 확장한 값)이 u의 한쪽에만 있으면 상수다. 풀 수 없는 제약을 펼 때 알아낸다(오류 문구)
    auto side = [&](bool mx) { vector<std::pair<int, bool>> as;   // true: 그 값이 u 이하다
      for (size_t k = W; k-- > 0;) { const Lit l = x[k]; bool b = l == LT;
        if (l > 1) { size_t i = 0; while (i < as.size() && as[i].first != l >> 1) i++; if (i == as.size()) as.push_back({l >> 1, mx != ((l & 1) != 0)}); b = as[i].second != ((l & 1) != 0); }
        if (b != (u[k] == LT)) return !b; }
      return true; };
    if (side(true)) return LT;
    if (!side(false)) return LF;
    const Lit o = sat.newVar(false); vector<int> cl;
    auto put = [&](const Vec& c, size_t k, bool le) {   // le: {~o, ~x[k], c가 1인 윗자리의 ~x}, 아니면 {o, x[k], c가 0인 윗자리의 x}
      cl.assign(1, le ? o ^ 1 : o); const Lit flip = le ? 1 : 0;
      for (size_t q = k; q < W; q++) if (q == k || (c[q] == LT) == le) { Lit l = x[q] ^ flip; if (l == LT) return; if (l != LF) cl.push_back(l); }
      sat.addClause(cl); };
    for (size_t k = 0; k < W; k++) { if (u[k] != LT) put(u, k, true); if (v[k] == LT) put(v, k, false); }
    return o; }
  static bool isK(const Vec& v) { for (Lit l : v) if (l > 1) return false; return true; }
  Lit ltv(const Vec& a, const Vec& b, bool sg) {   // a < b
    if (!a.empty() && isK(a) != isK(b)) {   // 한쪽이 상수: a < b는 b <= a의 부정
      Vec x = a, y = b; if (sg) { x.back() ^= 1; y.back() ^= 1; }
      if (isK(a)) return leK(y, x) ^ 1;
      for (Lit& l : x) l ^= 1; for (Lit& l : y) l ^= 1; return leK(x, y) ^ 1; }   // a >= b는 ~a <= ~b
    Lit lt = LF; for (size_t i = 0; i < a.size(); i++) { Lit x = a[i], y = b[i]; if (sg && i + 1 == a.size()) std::swap(x, y); lt = Or(And(x ^ 1, y), And(Xor(x, y) ^ 1, lt)); } return lt; }
  void udivmod(const Vec& n, const Vec& d, Vec& q, Vec& r) {   // 부호 없는 나눗셈 회로: 윗자리부터 한 비트씩 내려 받아 빼 본다. n과 d가 정해지면 전파만으로 q, r이 나온다. d가 0일 때의 값은 쓰이지 않는다
    size_t W = n.size(), D = W, top = W; q.assign(W, LF); r.assign(W, LF);
    while (D > 0 && d[D - 1] == LF) D--;       // d < 2^D 이므로 나머지도 D비트다
    while (top > 0 && n[top - 1] == LF) top--;   // 위쪽의 상수 0은 몫에 0만 보탠다
    if (D == 0) return;
    bool pow2 = d[D - 1] == LT; for (size_t i = 0; i + 1 < D; i++) pow2 = pow2 && d[i] == LF;
    if (pow2) { for (size_t i = 0; i < W; i++) { if (i + D - 1 < W) q[i] = n[i + D - 1]; if (i + 1 < D) r[i] = n[i]; } return; }   // 2의 거듭제곱인 상수: 자리 옮김
    Vec nd(D + 1, LT), t(D + 1), s(D + 1); for (size_t j = 0; j < D; j++) nd[j] = d[j] ^ 1;
    for (size_t i = top; i-- > 0;) {
      t[0] = n[i]; for (size_t j = 0; j < D; j++) t[j + 1] = r[j];
      Lit c = LT; for (size_t j = 0; j <= D; j++) { Lit x = Xor(t[j], nd[j]); s[j] = Xor(x, c); c = Or(And(t[j], nd[j]), And(x, c)); }   // t - d. 올림이 나오면 t >= d
      q[i] = c; for (size_t j = 0; j < D; j++) r[j] = Mux(c, s[j], t[j]); }
    addTough(n, d, q); addTough(n, d, r); }
  void divmod(const Vec& n, const Vec& d, bool sg, Vec& q, Vec& r) {   // 부호가 있으면 크기로 나눈 뒤 부호를 붙인다(몫은 0 쪽으로, 나머지는 피제수의 부호)
    if (!sg) { udivmod(n, d, q, r); return; }
    Lit sn = n.back(), sd = d.back(); Vec uq, ur; udivmod(muxv(sn, negv(n), n), muxv(sd, negv(d), d), uq, ur); q = muxv(Xor(sn, sd), negv(uq), uq); r = muxv(sn, negv(ur), ur); }
  Vec shiftv(const Vec& a, const Vec& sh, bool left, bool arith) {
    size_t W = a.size(); Lit fill = arith ? a.back() : LF, over = LF; Vec cur = a;
    for (size_t k = 0; k < sh.size(); k++) {
      Lit s = sh[k]; if (s == LF) continue; if (k >= 31 || ((size_t)1 << k) >= W) { over = Or(over, s); continue; }
      size_t n = (size_t)1 << k; Vec nx(W); for (size_t i = 0; i < W; i++) nx[i] = Mux(s, left ? (i >= n ? cur[i - n] : LF) : (i + n < W ? cur[i + n] : fill), cur[i]); cur = nx; }
    if (over != LF) for (Lit& l : cur) l = Mux(over, left ? LF : fill, l);
    return cur; }

  // ---- 값
  BV konst(const Value& v, u32 W, bool sg) {   // 정수 값 v를 W비트로 맞춘 상수
    BV r; r.b.assign(W, LF); if (v.k != VK::Int || !v.w) { r.x = LT; sawX = true; return r; }
    const u64* q = v.words(); u32 n = nW(v.w);
    for (u32 i = 0; i < W; i++) { u32 j = i < v.w ? i : v.w - 1; if (i >= v.w && !sg) break; bool a = q[j / 64] >> (j % 64) & 1, z = q[n + j / 64] >> (j % 64) & 1; if (z) { r.x = LT; sawX = true; } else if (a) r.b[i] = LT; }
    return r; }
  static BV ext(BV a, u32 W, bool sg) { Lit fill = sg && !a.b.empty() ? a.b.back() : LF; a.b.resize(W, fill); return a; }
  B3 b3(const BV& v) { Lit o = orv(v.b); return {And(o, v.x ^ 1), And(o ^ 1, v.x ^ 1)}; }
  BV bv(B3 c) { BV r; r.b = {c.t}; r.x = And(c.t ^ 1, c.f ^ 1); return r; }
  struct Tr { CS& s; vector<const SolveVar*>* old; vector<const SolveVar*> got; Tr(CS& c) : s(c), old(c.trace) { s.trace = &got; } ~Tr() { s.trace = old; if (old) old->insert(old->end(), got.begin(), got.end()); } };
  // RNode의 full: 값의 모든 비트(상수 포함), cin: 덧셈의 자리마다 들어오는 올림. 마디 먼저 굳히기(prepTree, rootFirst, nodeFirst)가 쓴다
  // sum()의 덧셈 트리: 마디(둘을 더한 값)의 비트와 부모. rleaf: 난수 변수가 든 원소가 처음 들어간 마디
  struct RNode { Vec bits; int up, kid[2]; Vec full, cin; }; vector<RNode> rnodes; std::unordered_map<const SolveVar*, vector<std::pair<int, int>>> rleaf;   // kid: 자식 마디. 원소면 -1 - (rterms의 자리)
  vector<Vec> rterms;
  typedef __int128 I128; struct NIv { I128 lo, hi; };
  // 미뤄 만드는 합(lateSums): 항의 맨 윗자리가 열려 있는 큰 합은 펼 때 결과 자리(P)만 두고, 절을 다 넣은 뒤 항의 범위를 보고 덧셈 트리를 값의 범위만큼 좁게 만든다
  struct Late { size_t sum; vector<vector<const SolveVar*>> tv; double pbase; }; vector<Late> lates;   // sum: sums의 자리(base, n, W, root는 거기에 있다)
  static bool narrowOff() { static const bool v = getenv("VSIM_CONS_NONARROW") != nullptr; return v; }   // 검증용: 합을 미루지 않고 전처럼 펼 때 온 폭으로 만든다
  static bool subOff() { static const bool v = getenv("VSIM_CONS_NOSUB") != nullptr; return v; }   // 검증용: 뺄셈이 낀 긴 식을 트리 둘의 차로 묶지 않는다(전처럼 `+`만 묶고 뺄셈은 일렬로)
  static bool affOff() { static const bool v = getenv("VSIM_CONS_NOAFF") != nullptr; return v; }   // 검증용: sum() with (item ± 상수)를 원소의 합으로 바꿔 펴지 않는다(전처럼 항마다 그 식)
  static bool wrapOff() { static const bool v = getenv("VSIM_CONS_NOWRAP") != nullptr; return v; }   // 검증용: 폭에서 잘려 도는 합을 넓은 트리로 만들지 않는다(전처럼 온 폭의 트리)
  static bool prodOff() { static const bool v = getenv("VSIM_CONS_NOPROD") != nullptr; return v; }   // 검증용: product()를 미루지 않고 전처럼 펼 때 온 폭의 곱셈기로 만든다
  struct PNode { Vec v; int kid[2]; bool full; };   // 곱셈 트리의 마디: 비트(값의 구간이 들어가는 폭. 넘치면 결과의 폭으로 잘린 값)와 자식(마디, 음수면 -1 - 항의 자리). full: 잘린 값이다
  struct LateP { vector<Vec> ts; Vec root; vector<NIv> iv; vector<PNode> nodes; bool calc = false; }; vector<LateP> lprods;   // iv: 항의 구간. calc: 모든 항의 구간을 안다(prodFirst가 쓴다)
  bool prodCalc = true, prodUsed = false;   // prodCalc: 곱의 마디를 셈으로 굳힌다(막다른 길이었으면 solveCons가 끄고 다시 푼다). prodUsed: 이번에 그렇게 굳힌 마디가 있다   // 미뤄 만드는 곱(lateProds): 항(결과의 폭으로 편 것)과 결과 자리
  std::unordered_map<int, u32> nwrap;   // 넓게 만든 합(잘려 도는 합)의 뿌리 마디 -> 결과의 폭. 뿌리의 아랫자리만 결과에 이어져 있고 윗자리는 넘친 횟수다
  static u32 swOf(NIv v) { u32 w = 1; while (w < 127 && (v.lo < -((I128)1 << (w - 1)) || v.hi >= ((I128)1 << (w - 1)))) w++; return w; }   // 구간이 들어가는 가장 좁은 부호 있는 폭
  struct USet { vector<Vec> leaf; Lit on; vector<Vec> d[2]; vector<SolveVar*> sv[2]; Vec troot[2]; u32 tW[2] = {0, 0}; u64 tc0[2] = {0, 0}; vector<u64> vals, hv; vector<SolveVar*> ev; }; vector<USet> usets;   // unique 하나: 원소의 비트, "서로 다르다"의 리터럴, 정렬된 쪽의 d(부호 없는 순서, 부호 있는 순서)
  struct SumRec { size_t base, n; Vec root; u32 W; vector<std::pair<Lit, double>> pend; bool sorted = false; }; vector<SumRec> sums;   // 합(항이 넷 이상인 덧셈 트리)마다: 항(rterms의 base부터 n개), 결과, 폭, 미뤄 둔 마디의 결정 순서(sortedView가 쓰거나 버린다)
  // v의 값을 정하는 동안의 결정 순서: v의 부모 마디, 그 형제 가지 전체, 한 단 위의 마디, 그 형제 가지, …. v가 지난 답과 달라진 만큼을 가까운 형제부터 받아 보고, 못 받으면 한 단 위로 넘긴다
  // 결정 순서가 트리의 고정된 순서면 형제 가지가 한참 뒤에야 결정돼, 충돌 하나마다 그 사이의 결정 수천 개를 되돌렸다 다시 한다(1024개에서 호출당 27초 → 3초)
  void focus(const SolveVar& v) {
    auto it = rleaf.find(&v); if (it == rleaf.end()) return;
    vector<int> st;
    for (auto [n, prev] : it->second) {
      double r = 2e9 + 2.0 * (double)rnodes.size() + 2;
      auto put = [&](const Vec& b) { r -= 1; for (size_t k = 0; k < b.size(); k++) if (b[k] > 1 && sat.fixed(b[k]) < 0) sat.prio(b[k], r + (double)k / 128); };
      for (; n >= 0; prev = n, n = rnodes[(size_t)n].up) {
        put(rnodes[(size_t)n].bits);
        for (int c : rnodes[(size_t)n].kid) if (c != prev) st.push_back(c);
        while (!st.empty()) { int c = st.back(); st.pop_back(); if (c < 0) { put(rterms[(size_t)(-1 - c)]); continue; } put(rnodes[(size_t)c].bits); st.push_back(rnodes[(size_t)c].kid[1]); st.push_back(rnodes[(size_t)c].kid[0]); }
        bool open = false; for (Lit l : rnodes[(size_t)n].bits) if (sat.fixed(l) < 0) { open = true; break; }
        if (!open) break; } } }   // 이 마디의 값이 굳었으면 그 위의 트리는 v와 무관하다(nodeFirst가 굳힌 마디)
  std::unordered_set<const SolveVar*> idxVars;   // 난수 인덱스에 쓰인 변수. 배열의 모든 원소를 한 묶음으로 이으므로 값을 고를 때 먼저 정한다(정해지면 묶음이 다시 갈라진다)
  BV anyIdx(BX* ix) { Tr tr(*this); BV r = any(ix); idxVars.insert(tr.got.begin(), tr.got.end()); return r; }
  Vec& bitsOf(SolveVar& v) {   // 처음 쓰일 때 SAT 변수를 만든다. enum은 이름 있는 값만 갖는다 (18.4)
    if (trace) trace->push_back(&v);
    if (!v.bits.empty()) return v.bits; v.bits.resize(v.w); for (Lit& l : v.bits) l = sat.newVar();
    if (v.ty->k == Type::Enum && !v.ty->en.empty()) { Vec any; for (auto& m : v.ty->en) any.push_back(eqv(v.bits, konst(m.v, v.w, false).b)); sat.addClause(any); }
    return v.bits; }

  // ---- 상태 식: 시뮬레이터의 식 계산을 쓴다
  Ex* exOf(BX* b, u32 W, int mode) {   // mode 0/1: lowerCtx(W, 부호), 2: lowerBool, 3: lower
    auto key = std::make_tuple(b, W, mode); auto it = p->ex.find(key); if (it != p->ex.end()) return it->second;
    FrameInfo* sv = gElab->curFi; gElab->curFi = p->fi; Ex* e = nullptr; gElab->oobMark = true;   // 이 식의 원소 읽기는 범위 밖을 센다(호출한 함수의 몸은 따로 컴파일되어 세지 않는다)
    try { e = mode == 2 ? gElab->lowerBool(b) : mode == 3 ? gElab->lower(b) : gElab->lowerCtx(b, W, mode == 1); } catch (CompileError&) { e = nullptr; }
    gElab->curFi = sv; gElab->oobMark = false; if (!e) rtFatal("compilation of a constraint failed"); return p->ex[key] = e; }
  bool locOf(BX* b, Loc& L) {   // b가 가리키는 자리. null 객체를 거치면 false
    Lx*& lx = p->lx[b];
    if (!lx) { FrameInfo* sv = gElab->curFi; gElab->curFi = p->fi; gElab->oobMark = true; try { lx = gElab->lowerL(b); } catch (CompileError&) { lx = nullptr; } gElab->curFi = sv; gElab->oobMark = false; if (!lx) rtFatal("compilation of a constraint failed"); }
    SoftNull soft; u32 o0 = gOob; try { lx->loc(f, L); } catch (NullSoft&) { return false; } if (gOob != o0) L.v = nullptr; return true; }   // 인덱스 식이 범위 밖을 읽었으면 가리키는 자리가 없다(a[s[9]])
  bool holds(const Value* v) {   // 이 값(집합체면 그 안)에 난수 변수가 있는가
    if (at.count(v)) return true; if (v->k != VK::Agg) return false; auto it = aggHas.find(v); if (it != aggHas.end()) return it->second;
    bool r = false; Agg* g = v->g; if (g->k == Agg::Assoc) { for (auto& e : *g->m) if ((r = holds(&e.second))) break; } else for (size_t i = 0; i < g->size() && !r; i++) r = holds(&g->at(i));
    return aggHas[v] = r; }
  static void differ(vector<int>& cl, const vector<int>& bits, u64 val, u32 w) { for (u32 i = 0; i < w; i++) cl.push_back(val >> i & 1 ? bits[i] ^ 1 : bits[i]); }   // 절에 "bits != val"을 보탠다
  static bool overlaps(const Loc* part, const SolveVar& q) { return !part || (part->lsb < q.lsb + (i64)q.w && q.lsb < part->lsb + (i64)part->w); }
  static Loc plLoc(const Pl& q) { Loc L; L.v = q.v; L.lsb = q.lsb; L.w = q.w; L.part = q.part; return L; }
  bool holdsLoc(const Loc& L) {
    auto it = at.find(L.v); if (it == at.end()) return holds(L.v);
    for (int i : it->second) if (overlaps(L.part ? &L : nullptr, vars[(size_t)i])) return true; return false; }
  bool holdsPl(const Pl& q) { return holdsLoc(plLoc(q)); }
  // ---- 크기를 제약으로 정하는 배열 (18.5.8.1): 크기를 먼저 풀고, 그 배열의 원소를 보는 제약은 크기를 정한 뒤에 편다
  SolveArr* randArr(const Value* v) { if (arrAt.empty()) return nullptr; auto it = arrAt.find(v); return it == arrAt.end() ? nullptr : &arrs[(size_t)it->second]; }
  void touch(const Value* v) { if (!v || v->k != VK::Agg) return; if (SolveArr* a = randArr(v)) { if (a->pend) throw Defer{}; a->seen = true; } }   // 배열 v의 내용을 본다
  Value* arrOf(BX* a) {   // 배열 식 a(좌변)가 가리키는 배열. 그 배열을 담은 바깥 배열의 크기가 아직이면 미룬다
    if (!gElab->isLv(a)) return nullptr;
    if (a->op == BO::Elem || a->op == BO::Field || a->op == BO::Slice) { for (size_t i = 1; i < a->k.size(); i++) if (hasRand(a->k[i])) throw Unsup{a->loc, "an index"}; hasRand(a->k[0]); }
    Loc L; return locOf(a, L) ? L.v : nullptr; }
  BV sizeBV(SolveArr& a) {   // 난수인 크기: 0 이상, 큐는 선언한 한계까지
    if (!a.pend) { a.pend = true; if (a.seen) redo = true; }
    SolveVar& v = a.sz;
    if (v.bits.empty()) {
      v.w = 32; v.ty = tyInt; v.bits.resize(32); for (Lit& l : v.bits) l = sat.newVar(); sat.add({v.bits[31] ^ 1});
      if (a.ty->k == Type::Queue && a.ty->maxSize >= 0) sat.add({ltv(konst(Value::mkInt(32, (u64)a.ty->maxSize), 32, false).b, v.bits, true) ^ 1}); }
    BV r; r.b = v.bits; return r; }
  int walked(BX* b) {   // 좌변의 자리를 Lx로 구할 수 없는가. 2: 난수 인덱스를 거친다, 1: with 절의 item에서 시작한다
    int r = 0;
    for (;; b = b->k[0]) switch (b->op) {
      case BO::Sig: return !alias.empty() && alias.count(b->sig) ? std::max(r, 1) : r;
      case BO::Elem: case BO::Sel: case BO::Slice: for (size_t i = 1; i < b->k.size(); i++) if (hasRand(b->k[i])) r = 2; break;
      case BO::Field: case BO::Conv: case BO::Prop: break;
      default: return r; } }
  // 배열 메서드의 with 절을 원소 하나에 묶는다(item, index의 값과 alias). 없어질 때 전의 것으로 되돌린다
  struct Bind { CS& s; WithInfo* w; Value it, ix; bool had = false; Pl old{};
    Bind(CS& c, WithInfo* q) : s(c), w(q) { if (!w) return; it = w->it->v; ix = w->ix->v; auto f = s.alias.find(w->it); if (f != s.alias.end()) { had = true; old = f->second; } }
    ~Bind() { if (!w) return; w->it->v = std::move(it); w->ix->v = std::move(ix); if (had) s.alias[w->it] = old; else s.alias.erase(w->it); }
    void set(Value* el, Value idx, u32 elW) { w->it->v = *el; w->ix->v = std::move(idx); s.alias[w->it] = {LT, el, 0, elW, false}; } };
  template <class F> void eachEl(const Type* at, Agg* g, F&& fn) {   // 배열의 원소마다 fn(원소, 인덱스 값). fn이 true를 돌려주면 그만 돈다
    if (g->k == Agg::Assoc) { for (auto& e : *g->m) if (fn(&e.second, keyVal(e.first, at->key))) return; }
    else for (size_t i = 0; i < g->size(); i++) if (fn(&g->at(i), Value::mkInt(32, (u64)(at->k == Type::Fixed ? (at->l <= at->r ? at->l + (i64)i : at->l - (i64)i) : (i64)i)))) return; }
  // with 절이 있는 메서드 b의 with 식을 원소마다 묶어 fn()을 부른다(true면 그만 돈다). 묶지 않고 보면 item이 지난번에 남은 값(처음에는 null)이라 객체 배열의 item.v가 딴 객체를 가리킨다.
  // 배열을 알 수 없으면(좌변이 아니거나 난수 인덱스를 거친다) 묶지 않고 fn()을 한 번 부른다
  template <class F> void withEach(BX* b, F&& fn) {
    auto* wi = (WithInfo*)b->aux; BX* arr = b->k.empty() ? nullptr : b->k[0]; Value* av = nullptr;
    if (arr && arr->ty->array()) try { av = arrOf(arr); } catch (Unsup&) {}
    if (!av || av->k != VK::Agg) { fn(); return; }
    Bind keep(*this, wi); eachEl(arr->ty, av->g, [&](Value* el, Value idx) { keep.set(el, std::move(idx), arr->ty->el->w); return fn(); }); }
  bool hasRand(BX* b) {   // b의 값이 난수 변수에 달려 있는가
    if (!b || b->isConst) return false;
    switch (b->op) {
      case BO::Const: case BO::Unbased: case BO::Null: case BO::This: case BO::TypeR: case BO::ScopeR: case BO::ModR: return false;
      case BO::Sig: case BO::Local: {
        if (b->op == BO::Sig && (!b->sig || (b->sym && b->sym->k == Symbol::Param))) return false;
        if (b->op == BO::Sig && !alias.empty()) { auto it = alias.find(b->sig); if (it != alias.end()) return holdsPl(it->second); }
        Loc L; if (!locOf(b, L) || !L.v) return false; touch(L.v); return holdsLoc(L); }
      case BO::Prop: {
        if (hasRand(b->k[0])) return true; Value t; const Value* h = nullptr; { SoftNull soft; try { h = exOf(b->k[0], 0, 3)->evp(f, t); } catch (NullSoft&) { return false; } }
        if (h->k != VK::Obj || !h->o || h->o->otype != OT_CLASS || (size_t)b->n >= ((ClassObj*)h->o)->p.size()) return false; const Value* pv = &((ClassObj*)h->o)->p[(size_t)b->n]; touch(pv); return holds(pv); }
      case BO::Elem: case BO::Field: case BO::Sel: case BO::Slice: {
        for (size_t i = 1; i < b->k.size(); i++) if (hasRand(b->k[i])) return true;
        if (!hasRand(b->k[0])) return false; if (!gElab->isLv(b)) return true;
        if (int wk = walked(b)) { if (wk == 2) return true; vector<Pl> ps; Lit px = LF; places(b, ps, px); for (Pl& q : ps) if (holdsPl(q)) return true; return false; }
        Loc L; if (!locOf(b, L) || !L.v) return false; touch(L.v); return holdsLoc(L); }
      case BO::Method:
        if (isSize(b)) { Value* v = arrOf(b->k[0]); return v && randArr(v); }   // 크기를 이미 정한 배열의 size()는 상태다
        if (b->name && !b->k.empty() && b->k[0]->ty->k == Type::Assoc && (*b->name == "num" || *b->name == "size" || *b->name == "exists")) { for (size_t i = 1; i < b->k.size(); i++) if (hasRand(b->k[i])) return true; return false; }   // 연관 배열은 원소만 난수다
        break;
      default: break; }
    for (BX* k : b->k) if (hasRand(k)) return true;
    if (b->op == BO::Method && b->aux) { BX* e = ((WithInfo*)b->aux)->e; bool r = false; withEach(b, [&] { return r = hasRand(e); }); return r; }
    if (b->op == BO::Agg && b->aux) return hasRand((BX*)b->aux);
    return false; }

  // ---- 난수 인자의 함수 호출 (18.5.12): 함수는 풀기 전에 부르고 결과는 상태다. 그래서 인자에 쓰인 난수 변수를 먼저 정한다.
  // 호출을 만난 제약은 이번에는 빼고(Wait), 인자의 변수를 waits에 모은다. solveCons가 나머지 제약으로 그 변수만 정해 상태로 굳힌 뒤 처음부터 다시 편다.
  // 호출 안에 또 호출이 있으면(f(g(x) + y)) 가장 안쪽 호출의 인자(x)부터다
  // 순서: 호출의 인자인 변수는 그 제약의 다른 변수보다 먼저다(a[i] == f(a[i-1])이면 a[0], a[1], … 순). 그래서 미룬 제약마다 (인자의 변수, 다른 변수)를 적어 두고,
  // 어느 미룬 제약에서도 "다른 변수"가 아닌 인자 변수만 이번에 정한다(stage). 그런 변수가 없으면 순환이다
  vector<SolveVar*> waits; bool sizeWait = false; struct WaitC { vector<SolveVar*> a, o; }; vector<WaitC> waitcs; SrcLoc wloc{};
  void itemVars(CItem* it) {   // 제약 항목에 나온 난수 변수를 waits 뒤에 모은다
    argVars(it->e, false); for (BX* b : it->list) argVars(b, false); for (BX* b : it->list2) argVars(b, false);
    for (DItem& d : it->dist) { argVars(d.in, false); argVars(d.wt, false); argVars(d.lo, false); argVars(d.hi, false); }
    for (FDim& d : it->dims) argVars(d.arr, false);
    for (CItem* k : it->a) itemVars(k); for (CItem* k : it->b) itemVars(k); }
  void waited(CItem* it, size_t from) {   // 항목 it이 Wait로 미뤄졌다
    WaitC w; w.a.assign(waits.begin() + (std::ptrdiff_t)from, waits.end()); size_t n = waits.size(); wloc = it->loc;
    try { itemVars(it); } catch (Unsup&) {} catch (Defer&) {} catch (Wait&) {}
    std::unordered_set<const SolveVar*> as(w.a.begin(), w.a.end()); for (size_t i = n; i < waits.size(); i++) if (!as.count(waits[i])) w.o.push_back(waits[i]);
    waits.resize(n); waitcs.push_back(std::move(w)); }
  vector<SolveVar*> stage() {
    std::unordered_set<const SolveVar*> later; for (WaitC& w : waitcs) later.insert(w.o.begin(), w.o.end());
    vector<SolveVar*> all = waits, now; std::sort(all.begin(), all.end()); all.erase(std::unique(all.begin(), all.end()), all.end());
    for (SolveVar* v : all) if (!later.count(v)) now.push_back(v);
    if (!now.empty()) return now;
    if (once(wloc)) rtWarn(wloc, "the function calls in the constraints create a circular ordering of the random variables; their arguments are solved together");   // 18.5.12는 오류라고 한다
    return all; }
  static bool sysGate(const BX* b) { if (!b->name) return false; const string& n = *b->name; return (n == "$countones" || n == "$onehot" || n == "$onehot0") && b->k.size() == 1 && b->k[0]->ty->bits(); }   // 논리식으로 펴는 system function
  void argVars(BX* b, bool sizes = true) {   // 식 b가 기대는 난수 변수. sizes: 호출의 인자를 본다(난수인 배열 크기를 만나면 크기를 정하는 단계가 필요하다고 적는다). 아니면 호출 밖의 변수만 모은다
    if (!b || !hasRand(b)) return;
    if (!sizes && (b->op == BO::Call || (b->op == BO::Sys && !sysGate(b)))) return;   // 호출의 인자는 "다른 변수"가 아니다
    if (b->op == BO::Sig && !alias.empty()) { auto it = alias.find(b->sig); if (it != alias.end()) { Loc L = plLoc(it->second); under(L.v, L.part ? &L : nullptr, waits); return; } }
    if (isSize(b)) { if (!sizes) return; if (Value* v = arrOf(b->k[0])) if (SolveArr* a = randArr(v)) { sizeBV(*a); sizeWait = true; } return; }   // 크기는 배열 크기를 정하는 단계가 정한다
    if ((b->op == BO::Sig || b->op == BO::Local || b->op == BO::Prop || b->op == BO::Elem || b->op == BO::Field || b->op == BO::Sel || b->op == BO::Slice) && gElab->isLv(b) && !walked(b)) { Loc L; if (locOf(b, L) && L.v) under(L.v, L.part ? &L : nullptr, waits); return; }
    if (gElab->isLv(b) && walked(b) == 1) { vector<Pl> ps; Lit px = LF; places(b, ps, px); for (Pl& q : ps) { Loc L = plLoc(q); under(L.v, L.part ? &L : nullptr, waits); } return; }   // with 절의 item에서 시작한 자리(item.v)
    for (BX* k : b->k) argVars(k, sizes);
    if (b->op == BO::Method && b->aux) { BX* e = ((WithInfo*)b->aux)->e; withEach(b, [&] { argVars(e, sizes); return false; }); }
    if (b->op == BO::Agg && b->aux) argVars((BX*)b->aux, sizes); }
  bool inner(BX* b) {   // b 안에 난수 인자의 호출이 있으면 가장 안쪽 것의 인자 변수를 모은다
    if (!b || !hasRand(b)) return false;
    bool in = false; for (BX* k : b->k) in = inner(k) || in;
    if (b->op == BO::Method && b->aux) { BX* e = ((WithInfo*)b->aux)->e; withEach(b, [&] { in = inner(e) || in; return false; }); }
    if (in) return true;
    if (b->op != BO::Call && (b->op != BO::Sys || sysGate(b))) return false;
    for (BX* k : b->k) argVars(k); return true; }
  [[noreturn]] void call(BX* b, const char* what) {
    size_t n = waits.size(); sizeWait = false; inner(b);
    if (waits.size() > n) throw Wait{n}; if (sizeWait) throw Defer{};
    throw Unsup{b->loc, what}; }

  // ---- 난수 변수에 의존하는 식. ctx, self는 lower.cpp의 lowerCtx, lowerSelf와 같은 규칙이다
  BV any(BX* b) { if (!b->ty->bits()) throw Unsup{b->loc, "a value that is not integral"}; return ctx(b, b->ty->w, b->ty->sg); }
  BV bvAt(const Value* pv, i64 base, u32 w) {   // 자리 pv의 [base +: w]: 난수 변수의 비트는 SAT 변수, 나머지는 지금 값
    BV r; r.b.assign(w, LF); if (!pv || pv->k != VK::Int) { r.x = LT; sawX = true; return r; }
    const Value& sv = *pv; const u64* q = sv.words(); auto it = at.find(pv);
    for (u32 i = 0; i < w; i++) {
      i64 pos = base + i; SolveVar* rv = nullptr; if (it != at.end()) for (int k : it->second) { SolveVar& v = vars[(size_t)k]; if (pos >= v.lsb && pos < v.lsb + (i64)v.w) rv = &v; }
      if (rv) { r.b[i] = bitsOf(*rv)[(size_t)(pos - rv->lsb)]; continue; }
      if (pos < 0 || pos >= (i64)sv.w) { r.x = LT; sawX = true; continue; }
      V2 bit = wv::bit(q, sv.w, (u32)pos); if (bit.b) { r.x = LT; sawX = true; } else if (bit.a) r.b[i] = LT; }
    return r; }
  Lit eqK(const BV& iv, bool sg, i64 k) {   // iv == k
    u32 w = (u32)iv.b.size(); if (sg ? w < 64 && (k < -(1ll << (w - 1)) || k >= (1ll << (w - 1))) : k < 0 || (w < 63 && k >= (1ll << w))) return LF;
    Lit r = LT; for (u32 i = 0; i < w; i++) r = And(r, (i < 64 ? k >> i & 1 : k < 0) ? iv.b[i] : iv.b[i] ^ 1); return r; }
  Lit eqKey(const BV& iv, bool sg, const AKey& k) {   // 인덱스 iv가 연관 배열의 키 k를 가리킨다. mkKey와 같은 규칙이다: 64비트까지는 키 형의 부호로 늘린 값, 더 넓으면 워드 수만큼의 바이트열
    u32 w = (u32)iv.b.size(); Lit r = LT;
    if (w > 64) { if (!k.isStr || k.s.size() != (size_t)nW(w) * 8) return LF; for (u32 i = 0; i < (u32)nW(w) * 64; i++) { bool on = (u8)k.s[k.s.size() - 1 - i / 8] >> (i % 8) & 1; if (i < w) r = And(r, on ? iv.b[i] : iv.b[i] ^ 1); else if (on) return LF; } return r; }
    if (k.isStr || !w) return LF; u64 kv = sg ? k.v ^ (1ull << 63) : k.v;
    for (u32 i = 0; i < 64; i++) { Lit bit = i < w ? iv.b[i] : sg ? iv.b[w - 1] : LF; r = And(r, kv >> i & 1 ? bit : bit ^ 1); } return r; }
  bool stateIdx(BX* ix, i64& k) { Value q; u32 o0 = gOob; exOf(ix, 0, 3)->evv(f, q); if (q.k != VK::Int || q.hasX() || gOob != o0) return false; k = q.toI64(ix->ty->sg); return true; }
  // b(좌변)가 가리킬 수 있는 자리들. 난수 인덱스면 원소마다 "인덱스가 그 원소를 가리킨다"는 조건이 붙는다. 조건은 서로 겹치지 않고, 어느 것도 참이 아니면 범위 밖이다. px: 인덱스에 x가 있다
  void places(BX* b, vector<Pl>& out, Lit& px) {
    if (!walked(b)) { Loc L; if (locOf(b, L) && L.v) out.push_back({LT, L.v, L.part ? L.lsb : 0, b->ty->w, L.part}); return; }
    vector<Pl> in;
    switch (b->op) {
      case BO::Sig: out.push_back(alias[b->sig]); return;
      case BO::Conv: places(b->k[0], out, px); return;
      case BO::Field: {
        if (b->k[0]->ty->isUnion) throw Unsup{b->loc, "a member of a union"}; places(b->k[0], in, px);
        for (Pl& q : in) if (q.v->k == VK::Agg && (size_t)b->n < q.v->g->v.size()) out.push_back({q.g, &q.v->g->v[(size_t)b->n], 0, b->ty->w, false}); return; }
      case BO::Prop: {
        places(b->k[0], in, px);
        for (Pl& q : in) { const Value& h = *q.v; if (h.k != VK::Obj || !h.o || h.o->otype != OT_CLASS || (size_t)b->n >= ((ClassObj*)h.o)->p.size()) continue; Value* pv = &((ClassObj*)h.o)->p[(size_t)b->n]; touch(pv); out.push_back({q.g, pv, 0, b->ty->w, false}); } return; }
      case BO::Elem: {
        BX *a = b->k[0], *ix = b->k[1]; const Type* at = a->ty; places(a, in, px); bool rnd = hasRand(ix);
        if (at->k == Type::Assoc) {
          if (rnd) {   // 있는 키마다 "인덱스 == 키"가 조건이다. 없는 키를 가리키면 어느 조건도 참이 아니라 x다(ref)
            if (!ix->ty->bits()) throw Unsup{b->loc, "an index of an associative array that is not integral"};
            BV iv = anyIdx(ix); px = Or(px, iv.x); bool ksg = at->key && at->key->sg;
            for (Pl& q : in) { if (q.v->k != VK::Agg) continue; for (auto& e : *q.v->g->m) { Lit m = And(q.g, eqKey(iv, ksg, e.first)); if (m != LF) out.push_back({m, &e.second, 0, b->ty->w, false}); } }
            return; }
          Value kq; const Value* kv = exOf(ix, 0, 3)->evp(f, kq); if (kv->k == VK::Int && kv->hasX()) { px = LT; return; }
          AKey key = mkKey(*kv, at->key); for (Pl& q : in) { if (q.v->k != VK::Agg) continue; auto it = q.v->g->m->find(key); if (it != q.v->g->m->end()) out.push_back({q.g, &it->second, 0, b->ty->w, false}); } return; }
        if (!at->array()) throw Unsup{b->loc, "this expression"};
        BV iv; i64 k = 0; if (rnd) { iv = anyIdx(ix); px = Or(px, iv.x); } else if (!stateIdx(ix, k)) { px = LT; return; }
        for (Pl& q : in) {
          if (q.v->k != VK::Agg) continue; touch(q.v); Agg* g = q.v->g; size_t n = g->size();
          if (!rnd) { i64 pos = at->k == Type::Fixed ? at->pos(k) : k; if (pos >= 0 && pos < (i64)n) out.push_back({q.g, &g->at((size_t)pos), 0, b->ty->w, false}); continue; }
          for (size_t pos = 0; pos < n; pos++) { i64 kv = at->k == Type::Fixed ? (at->l <= at->r ? at->l + (i64)pos : at->l - (i64)pos) : (i64)pos; Lit m = And(q.g, eqK(iv, ix->ty->sg, kv)); if (m != LF) out.push_back({m, &g->at(pos), 0, b->ty->w, false}); } }
        return; }
      case BO::Sel: {   // 인덱스가 상태인 비트·부분 선택. 난수 인덱스는 ref가 값에서 고른다
        places(b->k[0], in, px); i64 k = b->n; if (b->k.size() > 1) { i64 i; if (hasRand(b->k[1])) throw Unsup{b->loc, "an index"}; if (!stateIdx(b->k[1], i)) { px = LT; return; } k = i * b->n2 + b->n; }
        if (k < 0 || k + (i64)b->sw > (i64)b->k[0]->ty->w) { px = LT; return; }
        for (Pl& q : in) out.push_back({q.g, q.v, q.lsb + k, b->sw, true}); return; }
      default: throw Unsup{b->loc, "this expression"};
    } }
  BV pickSel(BX* b) {   // 난수 인덱스의 비트·부분 선택 v[i], v[i +: n]: 고를 수 있는 위치마다 견준다. 범위를 벗어나면 x
    BX *a = b->k[0], *ix = b->k[1]; BV av = any(a), iv = any(ix), r; u32 bw = a->ty->w, sw = b->sw; r.b.assign(sw, LF); r.x = Or(av.x, iv.x); Lit hit = LF;
    for (i64 q = 0; b->n2 && q + sw <= bw; q++) {
      i64 d = q - b->n; if (d % b->n2) continue; Lit m = eqK(iv, ix->ty->sg, d / b->n2); if (m == LF) continue;
      hit = Or(hit, m); for (u32 i = 0; i < sw; i++) r.b[i] = Or(r.b[i], And(m, av.b[(size_t)q + i])); }
    r.x = Or(r.x, hit ^ 1); return r; }
  BV ref(BX* b) {   // 변수(의 원소, 멤버, 비트 선택)
    if (!b->ty->bits()) throw Unsup{b->loc, "a value that is not integral"};
    if (b->op == BO::Sel && b->k.size() > 1 && hasRand(b->k[1])) return pickSel(b);
    u32 w = b->ty->w; vector<Pl> ps; Lit px = LF; places(b, ps, px);
    if (ps.size() == 1 && ps[0].g == LT && px == LF) return bvAt(ps[0].v, ps[0].lsb, w);
    BV r; r.b.assign(w, LF); r.x = px; Lit hit = LF;
    if (px != LT) for (Pl& q : ps) { BV e = bvAt(q.v, q.lsb, w); hit = Or(hit, q.g); r.x = Or(r.x, And(q.g, e.x)); for (u32 i = 0; i < w; i++) r.b[i] = Or(r.b[i], And(q.g, e.b[i])); }
    r.x = Or(r.x, hit ^ 1); if (r.x == LT) sawX = true; return r; }
  // 항들을 둘씩 묶어 올라가며 합친다(ts[0]에 결과). sum() 등의 축약 메서드와 `+`로 길게 이은 식이 쓴다. kind: 0 더하기, 1 곱하기, 2 and, 3 or, 4 xor. tv: 항마다 그 안의 난수 변수
  // pbase: 매기는 결정 순서에 더하는 값, rec: 이 합을 sums에 적는다(sortedView가 만드는 합은 적지 않는다)
  // L: 미뤘던 합을 지금 만든다(항은 이미 rterms에 있고 결과는 L->P에 잇는다). nar: 항마다의 구간. 있으면 마디마다 그 값의 구간이 들어가는 폭으로만 더한다(full은 부호 확장해 W비트로 둔다)
  void fold(vector<Vec>& ts, const vector<vector<const SolveVar*>>& tv, u32 W, int kind, double pbase = 0, bool rec = true, const Late* L = nullptr, const vector<NIv>* nar = nullptr) {
    // 원소를 차례로 잇지 않고 둘씩 묶어 올라간다(연산이 모두 결합법칙을 따르므로 값은 같다). 일렬로 더하면 부분합의 폭이 단마다 한 비트씩 늘고 한 원소의 값이 끝까지 퍼지는 데 원소 수만큼의 단을 지난다
    const bool keep = ts.size() >= (size_t)PrepMin;   // full과 cin은 prepTree가 받는 합(항이 PrepMin개 이상)에서만 쓴다
    Vec cin; auto op = [&](vector<Lit>& a, const vector<Lit>& c) { switch (kind) { case 0: a = addv(a, c, LF, keep ? &cin : nullptr); break; case 1: a = mulv(a, c); break; default: for (u32 i = 0; i < W; i++) a[i] = kind == 2 ? And(a[i], c[i]) : kind == 3 ? Or(a[i], c[i]) : Xor(a[i], c[i]); break; } };
    if (kind == 1 && ts.size() >= 2 && W >= 2 && W <= 64 && !prodOff()) {   // 곱은 미룬다: lateProds가 절을 다 넣은 뒤 항의 범위를 보고 좁은 곱셈 트리로 만든다
      Vec P(W); for (Lit& l : P) l = sat.newVar(false);
      lprods.push_back({std::move(ts), P, {}, {}}); ts.assign(1, P); return; }
    size_t nterm = ts.size(); vector<int> id(nterm, -1), par(nterm, -1);   // id: 지금 ts[i]의 마디(-1이면 아직 원소 그대로), par: 원소가 처음 들어간 마디
    auto pos = [&](size_t start, u32 lv, u32 k) { return pbase + 1e9 * (1 - (((double)start + 1) * 64 - 2 * lv - (double)(k + 1) / 64) / ((double)nterm * 64 + 64)); };   // 뿌리부터, 왼쪽 가지부터, 마디 다음에 바로 그 자식(깊이 우선). 한 마디 안에서는 윗자리부터
    bool defer = kind == 0 && keep && nterm >= 4 && rec && !L && W >= 2 && W <= 64 && !narrowOff();
    if (defer) {   // 0 확장한 원소만의 합이라도 가장 큰 값들의 합이 폭을 넘으면(잘려 돈다) 미룬다: lateSums가 넓은 트리로 만든다
      bool top = false, zext = true; I128 cap = 0;
      for (const Vec& t : ts) { if (t.size() != W) { defer = false; break; } top = top || t[W - 1] > 1; if (t[W - 1] != LF) zext = false; else { u32 h = W; while (h && t[h - 1] == LF) h--; cap += ((I128)1 << h) - 1; } }
      defer = defer && (top || (zext && !wrapOff() && cap >= ((I128)1 << (W - 1)))); }   // 윗자리가 모두 상수면(0 확장한 원소) 덧셈이 이미 접혀서 좁다
    size_t rbase = L ? sums[L->sum].base : rterms.size(); SumRec* sr = nullptr; if (kind == 0 && nterm >= 4 && rec && !L) { sums.push_back({rbase, nterm, {}, W, {}}); sr = &sums.back(); }
    if (kind == 0 && nterm > 1 && !L) for (size_t j = 0; j < nterm; j++) { for (u32 k = 0; k < W; k++) if (ts[j][k] > 1) sat.first(ts[j][k], pos(j, 0, k)); rterms.push_back(ts[j]); }
    if (defer) {
      Vec P(W); for (Lit& l : P) l = sat.newVar(false);
      sr->root = P; lates.push_back({sums.size() - 1, tv, pbase}); ts.assign(1, P); return; }
    const bool quiet = L && sums[L->sum].sorted;   // 정렬된 쪽이 있는 합: 원래 트리의 마디는 먼저 결정하지 않는다(sortedView)
    vector<NIv> cur; auto fit = [](Vec& v, u32 w) { Lit s = v.back(); v.resize(w, s); };   // 부호 확장하거나 자른다
    if (nar) { cur = *nar; for (size_t j = 0; j < nterm; j++) if (u32 w = std::min(W, swOf(cur[j])); w < W || ts[j].size() != W) { within(ts[j], cur[j]); if (ts[j].back() > 1) sat.top(ts[j].back()); fit(ts[j], w); rterms[rbase + j] = ts[j]; fit(rterms[rbase + j], W); } }   // 좁힌 항: 윗자리는 부호 비트를 되풀이한 것으로 바꾼다(원래 비트는 구간 절이 잇는다)
    for (u32 lv = 1; ts.size() > 1; lv++) {
      size_t n = 0;
      for (size_t i = 0; i < ts.size(); i += 2) {
        if (i + 1 < ts.size()) {
          if (nar) { cur[i] = {cur[i].lo + cur[i + 1].lo, cur[i].hi + cur[i + 1].hi}; u32 w = std::min(W, swOf(cur[i])); fit(ts[i], w); fit(ts[i + 1], w); }
          op(ts[i], ts[i + 1]);
          if (kind == 0) {
            int nid = (int)rnodes.size(); rnodes.push_back({{}, -1, {0, 0}, keep ? ts[i] : Vec(), keep ? cin : Vec()}); if (nar) fit(rnodes.back().full, W);
            for (size_t j = i; j <= i + 1; j++) { if (id[j] >= 0) { rnodes[(size_t)id[j]].up = nid; rnodes[(size_t)nid].kid[j - i] = id[j]; } else { par[j << (lv - 1)] = nid; rnodes[(size_t)nid].kid[j - i] = -1 - (int)(rbase + (j << (lv - 1))); } }
            for (u32 k = 0; k < ts[i].size(); k++) if (ts[i][k] > 1) { rnodes.back().bits.push_back(ts[i][k]); if (sr) sr->pend.push_back({ts[i][k], pos(i << (lv - 1), lv, k)}); else if (!quiet) sat.first(ts[i][k], pos(i << (lv - 1), lv, k)); }
            id[i] = nid; } }
        if (n != i) { ts[n] = std::move(ts[i]); id[n] = id[i]; if (nar) cur[n] = cur[i]; } n++; }
      ts.resize(n); }
    for (size_t j = 0; j < nterm; j++) if (par[j] >= 0) for (const SolveVar* v : tv[j]) rleaf[v].push_back({par[j], -1 - (int)(rbase + j)});
    if (sr) sr->root = ts[0];
    if (L) { const Vec& P = sums[L->sum].root; fit(ts[0], W); if (P.size() < W) nwrap[id[0]] = (u32)P.size(); for (u32 k = 0; k < P.size(); k++) { sat.add({P[k] ^ 1, ts[0][k]}); sat.add({P[k], ts[0][k] ^ 1}); } }
  }
  // 미뤘던 합을 만든다(절을 다 넣고 기록을 마친 뒤, sample 전에 부른다). 항의 범위는 전파만으로 본 것이고, 어느 합의 트리도 없을 때 모두 구한다: 같은 원소는 어느 합에서나 같은 폭으로 좁혀진다(bundle이 자리를 맞춘다)
  // 합이 폭을 넘어 돌 수 있으면(잘려 도는 합) 트리를 잘리지 않는 폭 WT로 만들고 아랫자리만 결과에 잇는다(nwrap). WT가 64비트를 넘으면 좁히지 않고 전처럼 온 폭으로 만든다
  void lateSums() {
    // 잘려 도는 합의 항은 한 자리 넓혀서 더한다(2^W로 나눈 나머지만 같으면 되므로 0 확장이든 부호 확장이든 맞다). 같은 원소를 더 넓은 폭으로 더하는 다른 합(짝: `a.sum() with (int'(item))`)이 있으면
    // 그 합이 원소를 넓힌 방식(zx)과 폭(pw)을 따른다: 두 트리의 마디가 게이트까지 같아져 한 트리처럼 풀린다(따로 굳히면 서로 어긋난 값을 뽑는다). 짝이 없으면 부호 확장이다(전의 범위와 같다)
    vector<vector<NIv>> ivs(lates.size()); vector<char> zx(lates.size(), 0); vector<u32> pw(lates.size(), 0);
    for (size_t q = 0; q < lates.size() && !wrapOff(); q++) {
      const SumRec& S = sums[lates[q].sum];
      for (size_t p = 0; p < sums.size() && !pw[q]; p++) {
        const SumRec& T = sums[p]; if (p == lates[q].sum || T.n != S.n || T.W <= S.W || T.W > 64 || T.sorted) continue;
        int e = -1;   // 0: 부호 확장, 1: 0 확장
        for (size_t j = 0; j < S.n && e != 2; j++) {
          const Vec &a = rterms[S.base + j], &b = rterms[T.base + j]; if (a.size() != S.W || b.size() != T.W || !std::equal(a.begin(), a.end(), b.begin())) { e = 2; break; }
          for (u32 k = S.W; k < T.W && e != 2; k++) { const int x = b[k] == a.back() ? (a.back() == LF ? e : 0) : b[k] == LF ? 1 : 2; if (x >= 0) e = e >= 0 && e != x ? 2 : x; } }
        if (e != 2) { zx[q] = e != 0; pw[q] = T.W; } } }   // 윗자리가 모두 0인 항뿐이면 두 방식이 같다
    for (size_t q = 0; q < lates.size() && sat.ok; q++) { const SumRec& S = sums[lates[q].sum]; for (size_t j = 0; j < S.n; j++) { Vec t = rterms[S.base + j]; if (zx[q]) t.push_back(LF); ivs[q].push_back(termRange(t)); } }
    for (size_t q = 0; q < lates.size(); q++) {
      const Late& L = lates[q]; const size_t base = sums[L.sum].base, n = sums[L.sum].n; const u32 W = sums[L.sum].W;   // fold는 L이 있으면 sums와 lates를 늘리지 않는다
      vector<Vec> ts(rterms.begin() + (long)base, rterms.begin() + (long)(base + n)); bool ok = ivs[q].size() == n; NIv tot{0, 0};
      u32 WT = W;   // 트리의 폭. 범위의 합이 W비트를 넘으면(잘려 도는 합) 잘리지 않는 폭으로 만들고 아랫자리 W개만 결과에 잇는다: 2^W로 나눈 나머지는 같다
      if (ok) { for (NIv v : ivs[q]) { tot.lo += v.lo; tot.hi += v.hi; } const u32 w = swOf(tot); if (w > W) { if (w <= 64 && !wrapOff()) { WT = std::max(w, pw[q]); for (Vec& t : ts) t.push_back(zx[q] ? LF : t.back()); } else ok = false; } }
      fold(ts, L.tv, WT, 0, L.pbase, true, &L, ok ? &ivs[q] : nullptr); }
    lates.clear(); }
  // unique인 값들을 모두 더한 합(DESIGN.md "unique와 합"): 둘씩 다르다는 절만으로는 "서로 다른 n개의 합은 0+1+…+(n-1) 이상"을 풀이기가 세어서 알아내야 해서, 합이 그 근처면 conflict가 수십만이다
  // 그래서 값을 크기순으로 늘어놓은 s[0] < s[1] < …를 따로 두고 s[j] = j + d[j](d는 줄어들지 않는다)로 쓴다. 합은 순서와 무관하므로 Σa = Σd + n(n-1)/2다. 가장 작은 합은 d가 모두 0인 해라서 바로 나온다
  // a와 s는 "a[i]는 어느 s[j]와 같다", "s[j]는 어느 a[i]와 같다"로 잇는다. 더한 것은 모두 unique의 리터럴(on)이 참일 때만 건다(조건 아래의 unique)
  void sortedView() {
    std::unordered_map<Lit, std::pair<size_t, size_t>> at0;
    for (size_t g = 0; g < usets.size(); g++) for (size_t i = 0; i < usets[g].leaf.size(); i++) at0.emplace(usets[g].leaf[i][0], std::make_pair(g, i));
    struct M { bool ok; size_t g; bool bias; }; vector<M> ms; vector<int> mode(usets.size(), 0);   // mode: 그 unique의 합들이 쓴 순서(1: 부호 없는 순서, 2: 부호 있는 순서)
    for (size_t q = 0; q < sums.size(); q++) {
      SumRec& sr = sums[q]; bool ok = sr.W <= 64; size_t g = 0; vector<char> hit; int sg = -1;   // sg: 항이 원소를 부호 확장한 것인가(-1: 폭이 같아 어느 쪽이든 같다)
      for (size_t t = 0; t < sr.n && ok; t++) {
        auto it = at0.find(rterms[sr.base + t][0]); if (it == at0.end() || (t && it->second.first != g)) { ok = false; break; }
        g = it->second.first; const Vec& lf = usets[g].leaf[it->second.second]; if (hit.empty()) hit.assign(usets[g].leaf.size(), 0);
        if (hit[it->second.second]++ || lf.size() > sr.W) { ok = false; break; }
        for (size_t k = 0; k < sr.W && ok; k++) { Lit l = rterms[sr.base + t][k]; if (k < lf.size()) ok = l == lf[k]; else { int e = l == LF ? 0 : l == lf.back() ? 1 : 2; if (e == 2 || (sg >= 0 && sg != e)) ok = false; sg = e; } } }
      if (ok) ok = sr.n == usets[g].leaf.size();
      u64 n = sr.n, w = ok ? usets[g].leaf[0].size() : 0;
      if (ok && n * n * w > (1u << 21)) ok = false;   // 잇는 데 n*n*w개의 게이트가 든다
      ms.push_back({ok, g, sg == 1}); if (ok) mode[g] |= sg == 1 ? 2 : 1; }
    // 한 unique에 부호 있는 합과 부호 없는 합이 함께 걸리면 정렬된 쪽을 쓰지 않는다: 두 순서의 d를 따로 결정하면 서로 맞는지를(음수인 원소의 수) 풀이기가 찾아야 해서 훨씬 느리다
    for (size_t q = 0; q < sums.size(); q++) {
      SumRec& sr = sums[q]; bool ok = ms[q].ok && mode[ms[q].g] != 3; size_t g = ms[q].g; u64 n = sr.n, w = ok ? usets[g].leaf[0].size() : 0;
      if (ok && !useSorted) { canSort = true; ok = false; }   // 먼저 정렬된 쪽 없이 풀어 본다. 어려우면 sample이 3을 돌려주고 solveCons가 켜서 다시 편다
      if (!ok) { for (auto& p : sr.pend) sat.first(p.first, p.second); continue; }
      sr.sorted = true;   // 보통의 합: 마디를 먼저 결정한다. 정렬된 쪽이 있으면 원래 트리의 마디는 따라 정해지게 둔다(먼저 결정하면 고른 값들의 부분합 문제가 된다)
      USet& us = usets[g]; Lit off = us.on ^ 1; bool bias = ms[q].bias; vector<Vec>& d = us.d[bias];
      if (d.empty()) {
        d.assign(n, Vec(w)); for (Vec& x : d) for (Lit& l : x) l = sat.newVar();
        u64 top = w >= 64 ? ~0ull : (1ull << w) - 1; vector<Vec> sv(n);
        for (u64 j = 0; j < n; j++) {
          if (j + 1 < n) sat.add({off, ltv(d[j + 1], d[j], false) ^ 1}); else sat.add({off, ltv(constv(top - (n - 1), w), d[j], false) ^ 1});
          sv[j] = addv(d[j], constv(j, w), LF); if (bias) sv[j].back() ^= 1;   // 부호가 있으면 가장 작은 값(-2^(w-1))에서 센다
          svars.emplace_back(); SolveVar& v = svars.back(); v.w = (u32)w; v.ty = tyBit; v.bits = d[j]; us.sv[bias].push_back(&v); }
        vector<Vec> e(n, Vec(n)); for (u64 i = 0; i < n; i++) for (u64 j = 0; j < n; j++) e[i][j] = eqv(us.leaf[i], sv[j]);
        for (u64 i = 0; i < n; i++) { Vec c = e[i]; c.push_back(off); sat.addClause(c); c.assign(1, off); for (u64 j = 0; j < n; j++) c.push_back(e[j][i]); sat.addClause(c); } }
      vector<Vec> ts(n); vector<vector<const SolveVar*>> tv(n); for (u64 j = 0; j < n; j++) { ts[j] = d[j]; ts[j].resize(sr.W, LF); tv[j].push_back(us.sv[bias][j]); }
      fold(ts, tv, sr.W, 0, 1e9, false);   // sums에 적지 않으므로 sr은 그대로다
      u64 c0 = n * (n - 1) / 2; if (bias) c0 -= n << (w - 1);
      if (us.troot[bias].empty()) { us.troot[bias] = sr.root; us.tW[bias] = sr.W; us.tc0[bias] = c0; }
      Vec tot = addv(ts[0], constv(c0, sr.W), LF);
      for (u32 k = 0; k < sr.W; k++) sat.add({off, Xor(tot[k], sr.root[k]) ^ 1}); } }
  // 정렬된 쪽의 값을 셈으로 뽑아 한 번에 푼다(DESIGN.md "unique와 합"의 "값을 셈으로 뽑기"). d를 하나씩 고르면 변수마다 풀이 수십 번이 들고, 정렬된 쪽이 있는 묶음은 풀이 한 번이 비싸다(8비트 100개에 SAT 변수 24만 개)
  // 합이 굳어 있고 폭에서 잘리지 않으면 Σd를 안다. 원소마다 가질 수 있는 범위(전파만으로 본 것) 안에서 서로 다르고 합이 그 값인 배정을 고르게 뽑아(walkVals), d와 원소의 결정 방향으로 준 뒤 한 번 푼다
  // 다른 제약 때문에 그 집합이 안 되면 풀이기가 가까운 답으로 고친다. 풀리면 d를 그 답으로 굳힌다(원소는 굳히지 않는다: pick1이 굳은 값들 가운데서 후보를 뽑는다). 한도 안에 안 풀리면 전의 방식이다
  static bool guideOff() { static const bool v = getenv("VSIM_CONS_NOGUIDE") != nullptr; return v; }   // 검증용: 셈으로 뽑지 않는다(전의 방식)
  std::unordered_map<Lit, std::pair<size_t, size_t>> permOf;   // guide가 값을 굳힌 unique의 원소: 첫 비트 -> (unique, 원소의 자리)
  u64 leafEnd(const Vec& b, bool sg, bool mx) { const u64 r = probeEnd(b, sg, mx); return sg ? r ^ 1ull << (b.size() - 1) : r; }   // 전파만으로 본 원소의 가장 작은(큰) 값. 부호가 있으면 맨 위 비트를 뒤집어 크기순으로 둔 값이다
  // 원소마다 범위 iv[i] 안의 값을 하나씩, 서로 다르고 합이 sum이 되게 고르게 뽑는다(x[i]). 가장 작은 값들로 시작해 합을 맞춘 뒤 "한 원소를 δ 올리고 다른 원소를 δ 내린다"를 거듭한다
  // 걸음은 되돌리는 걸음과 확률이 같아서 가능한 배정마다 고르게 머문다. δ는 여러 크기에서 뽑는다. 범위가 한 값인 원소(a[0] == 200)는 움직이지 않는다. 그런 배정이 없거나 못 찾으면 false
  bool walkVals(const vector<std::pair<u64, u64>>& iv, unsigned __int128 sum, vector<u64>& x) {
    const u64 n = iv.size(); x.assign(n, 0); std::unordered_set<u64> in; u64 A = ~0ull, B = 0; for (auto& v : iv) { A = std::min(A, v.first); B = std::max(B, v.second); }
    // 시작: 위쪽 끝이 낮은 원소부터 제 범위의 가장 작은 빈 값을 준다(범위가 구간이라 이렇게 하면 배정이 있을 때 늘 찾는다)
    vector<u64> ord(n); for (u64 i = 0; i < n; i++) ord[i] = i; std::sort(ord.begin(), ord.end(), [&](u64 a, u64 b) { return iv[a].second != iv[b].second ? iv[a].second < iv[b].second : iv[a].first < iv[b].first; });
    unsigned __int128 cur = 0;
    for (u64 i : ord) { u64 v = iv[i].first; while (in.count(v)) { if (v == iv[i].second) return false; v++; } x[i] = v; in.insert(v); cur += v; }
    if (cur > sum) return false;
    // 모자란 합을 원소마다 조금씩 올려 채운다(한 번에 남은 양을 원소 수로 나눈 만큼까지: 한쪽으로 몰리지 않게)
    for (unsigned __int128 need = sum - cur; need > 0;) {
      const u64 cap = (u64)std::min<unsigned __int128>(std::max<unsigned __int128>(need / n, 1), ~0ull >> 2); bool any = false;
      mix(ord);
      for (u64 i : ord) { if (!need) break; u64 v = x[i] + (u64)std::min<unsigned __int128>(std::min<unsigned __int128>(cap, need), iv[i].second - x[i]); while (v > x[i] && in.count(v)) v--; if (v == x[i]) continue; need -= v - x[i]; in.erase(x[i]); in.insert(v); x[i] = v; any = true; }
      if (!any) return false; }
    u32 rb = 0; while (rb < 63 && (B - A) >> rb > 1) rb++;
    for (u64 t = 0, T = n > 1 ? std::min<u64>(2000000, 20 * n * n + 200 * n) : 0; t < T; t++) {   // 빠듯한 합은 움직일 수 있는 쌍이 드물어 걸음이 n*n에 비례해야 섞인다. 받아들인 걸음의 수로 멈추면 움직일 곳이 많은 배정이 더 자주 나온다
      const u64 i = rnd64() % n, j = rnd64() % n, dl = 1 + (rnd64() & ((2ull << (rnd64() % (rb + 1))) - 1)); if (i == j || iv[i].second - x[i] < dl || x[j] - iv[j].first < dl) continue;
      const u64 a = x[i] + dl, b = x[j] - dl; if (a == b || (a != x[j] && in.count(a)) || (b != x[i] && in.count(b))) continue;
      in.erase(x[i]); in.erase(x[j]); in.insert(a); in.insert(b); x[i] = a; x[j] = b; }
    for (int pass = 0; pass < 3; pass++) for (u64 i = n; i > 1; i--) { const u64 a = i - 1, b = rnd64() % i; if (x[b] >= iv[a].first && x[b] <= iv[a].second && x[a] >= iv[b].first && x[a] <= iv[b].second) std::swap(x[a], x[b]); }   // 값을 맞바꾸는 걸음: 누가 어느 값을 갖는지를 섞는다
    return true; }
  void guide(std::unordered_set<int>& done) {
    if (guideOff()) return;
    std::unordered_map<Lit, SolveVar*> byBit;   // 난수 변수의 첫 비트 -> 변수(처음 쓸 때 만든다)
    for (size_t g = 0; g < usets.size(); g++) for (int bias = 0; bias < 2; bias++) {
      USet& us = usets[g]; if (us.d[bias].empty() || us.troot[bias].empty() || !us.vals.empty() || !sat.ok || sat.fixed(us.on) != 1) continue;
      const u64 n = us.leaf.size(); const u32 w = (u32)us.leaf[0].size(), W = us.tW[bias]; if (w > 62) continue;
      if ((unsigned __int128)n << w > (unsigned __int128)1 << W) continue;   // 폭에서 잘려 돌 수 있는 합: Σd를 모른다
      u64 T = 0; bool known = true; for (u32 k = 0; k < W && known; k++) { int fx = sat.fixed(us.troot[bias][k]); if (fx < 0) known = false; else T |= (u64)(fx != 0) << k; }
      if (!known) continue;   // 합이 굳지 않았다(sum() < k, 다른 난수 변수와 같은 합)
      int open = -1; for (const Vec& dv : us.d[bias]) { for (Lit l : dv) if (sat.fixed(l) < 0) { open = l; break; } if (open >= 0) break; }
      if (open < 0) continue;
      const int key = sat.group(open); auto is = scopes.find(key); if (is == scopes.end() || done.count(key)) continue;
      vector<std::pair<u64, u64>> iv(n); bool sane = true; u64 A = ~0ull, B = 0; for (u64 i = 0; i < n; i++) { iv[i] = {leafEnd(us.leaf[i], bias != 0, false), leafEnd(us.leaf[i], bias != 0, true)}; sane = sane && iv[i].first <= iv[i].second; A = std::min(A, iv[i].first); B = std::max(B, iv[i].second); }
      if (!sane) continue;
      const u64 R = (T - us.tc0[bias]) & maskW(W); vector<u64> hv;   // hv[i]: 원소 i에 줄 값(크기순으로 둔 값)
      const unsigned __int128 tri = (unsigned __int128)n * (n - 1) / 2, S = (unsigned __int128)R + tri;
      // 해는 모두 [A, B] 안의 서로 다른 n개다: 합이 가장 작은 n개의 합보다 작거나 가장 큰 n개의 합보다 크면 풀 수 없다(풀이기는 이것을 세어서 알아내야 해서 오래 걸린다)
      if (B - A < n - 1 || S < (unsigned __int128)n * A + tri || S > (unsigned __int128)n * B - tri) { sat.add({us.on ^ 1}); return; }
      if (!walkVals(iv, S, hv)) continue;
      vector<u64> x = hv; std::sort(x.begin(), x.end());
      for (u64 j = 0; j < n; j++) aim(us.d[bias][j], x[j] - j, w, 1e13);
      vector<SolveVar*> ev(n, nullptr);   // ev[i]: 원소 i의 난수 변수(settle이 굳힐 수 있는 것만). 순서가 정해진 호출(solve-before)과 randc 원소는 뺀다
      if (befores.empty()) {
        if (byBit.empty()) for (SolveVar& v : vars) if (!v.bits.empty()) byBit[v.bits[0]] = &v;
        for (u64 i = 0; i < n; i++) { auto f = byBit.find(us.leaf[i][0]); if (f != byBit.end() && f->second->bits == us.leaf[i] && !f->second->cyc) ev[i] = f->second; } }
      for (u64 i = 0; i < n; i++) {
        if (bias) hv[i] ^= 1ull << (w - 1);
        aim(us.leaf[i], hv[i], w); }
      vector<int>& sc = is->second; const u64 lim = sat.limit; sat.limit = std::min<u64>(lim, 4000); int r = sat.solve({}, sc); sat.limit = lim;
      if (r != 1) continue;   // 0이면 풀 수 없는 제약이다: 뒤의 첫 풀이가 그렇게 알린다
      done.insert(key);
      for (u64 j = 0; j < n; j++) { SolveVar& v = *us.sv[bias][j]; fix(v, valOf(v)); us.vals.push_back((v.out.a + j) & maskW(w)); if (bias) us.vals.back() ^= 1ull << (w - 1); }
      for (u64 i = 0; i < n; i++) permOf.emplace(us.leaf[i][0], std::make_pair(g, (size_t)i));
      us.hv = std::move(hv); us.ev = std::move(ev); } }
  // guide가 나눠 준 값을 답에서 그대로 가진 원소(다른 제약이 막지 않았고 soft, dist도 바꾸지 않았다)는 그 값으로 굳힌다: 뽑은 집합에서 무작위로 받은 값이다. 풀이 한 번이 묶음의 크기에 비례해서 원소마다 풀어 보면 느리다
  // 답에서 값이 달라진 원소(다른 제약에 걸려 풀이기가 고쳤다)는 굳히지 않는다. pick1이 하나씩, 남은 값들 가운데서 후보를 뽑아 풀어 보며 정한다
  void settle() {
    for (USet& us : usets) for (size_t i = 0; i < us.ev.size(); i++) if (SolveVar* v = us.ev[i]; v && !v->solved) { const Value c = valOf(*v); if (c.a == us.hv[i]) fix(*v, c); } }
  // guide가 값을 굳힌 unique의 원소 v의 후보: 굳은 값들 가운데 다른 원소가 아직 갖지 않았고 v의 정해진 비트와 맞는 것에서 고르게 뽑는다
  bool permCand(const SolveVar& v, Value& c) {
    if (permOf.empty() || v.w > 64) return false;
    auto it = permOf.find(v.bits[0]); if (it == permOf.end()) return false;
    const USet& us = usets[it->second.first]; if (us.leaf[it->second.second] != v.bits) return false;
    std::unordered_set<u64> used; std::unordered_map<u64, size_t> holder;   // holder: 지난 답에서 그 값을 가진, 아직 굳지 않은 원소
    for (size_t i = 0; i < us.leaf.size(); i++) if (i != it->second.second) { u64 x = 0; bool all = true; for (u32 k = 0; k < v.w; k++) { Lit l = us.leaf[i][k]; int fx = sat.fixed(l); if (fx < 0) all = false; if (fx >= 0 ? fx != 0 : sat.val(l)) x |= 1ull << k; } if (all) used.insert(x); else holder[x] = i; }
    vector<u64> ok; for (u64 x : us.vals) if (!used.count(x)) { Value t = Value::mkInt(v.w, x); if (agrees(v, t)) ok.push_back(x); }
    if (ok.empty()) return false;
    c = Value::mkInt(v.w, ok[rnd64() % ok.size()]);
    // 지난 답에서 그 값을 가진 원소에는 v의 지난 값을 방향으로 준다: 둘을 맞바꾼 것이 다른 제약에 걸리지 않으면 충돌 없이 풀린다
    if (auto h = holder.find(c.a); h != holder.end()) aim(us.leaf[h->second], valOf(v).a, v.w);
    return true; }
  bool useSorted = false, canSort = false;   // useSorted: 정렬된 쪽을 만든다. canSort: 만들 수 있었는데 만들지 않았다
  std::deque<SolveVar> svars;   // 정렬된 쪽의 d[j]. 자리(at)가 없는 변수다: 값은 풀이를 쉽게 하려고만 정한다
  struct Spill { vector<Vec> ts; vector<vector<const SolveVar*>> tv; bool done = false; };
  Spill* flatOut = nullptr;   // 긴 덧셈·뺄셈 식의 항인 sum(): 트리를 따로 만들지 않고 항들을 여기에 넘긴다(`ctx`가 건다)
  BV reduce(BX* b) {   // 배열 축약 메서드 (18.5.8.2): 원소(with가 있으면 그 식)를 차례로 더한다. 폭과 빈 배열의 값은 methods.cpp와 같다
    Spill* flat = flatOut; flatOut = nullptr;   // with 식 안의 다른 축약 메서드는 제 트리를 만든다
    const string& n = *b->name; int kind = n == "sum" ? 0 : n == "product" ? 1 : n == "and" ? 2 : n == "or" ? 3 : n == "xor" ? 4 : -1; BX* arr = b->k[0];
    if (kind < 0 || b->k.size() != 1 || !b->ty->bits() || !arr->ty->array()) throw Unsup{b->loc, "this method call on a value"};
    Value* av = arrOf(arr); if (!av || av->k != VK::Agg) throw Unsup{b->loc, "this method call on a value"}; touch(av);
    auto* wi = (WithInfo*)b->aux; u32 W = b->ty->w; BV r; r.b.assign(W, kind == 2 ? LT : LF); if (kind == 1) r.b[0] = LT;
    Bind keep(*this, wi);
    vector<vector<Lit>> ts; vector<vector<const SolveVar*>> tv;
    auto term = [&](Value* el, Value idx) {
      Tr tr(*this);
      BV t; if (wi) { keep.set(el, std::move(idx), arr->ty->el->w); t = ext(any(wi->e), W, wi->e->ty->sg); } else t = bvAt(el, 0, W);
      r.x = Or(r.x, t.x); ts.push_back(std::move(t.b)); tv.push_back(tr.got); return false; };
    if (kind == 0 && wi && wi->e->ty->w == W && !affOff()) {
      // 항이 원소의 식인 합(DESIGN.md "항이 원소의 식인 합"): `item - 1`, `3 * item + k`처럼 with 식이 난수가 든 부분식 하나에 난수 없는 값을 더하고 빼거나 원소마다 같은 상수를 곱한 꼴이면
      // Σ(c·x + k) = c·Σx + Σk(같은 폭 W에서 잘려 도는 것까지 같다)로 편다. 항마다 덧셈·곱셈 회로를 두면 항의 범위가 전파로 나오지 않아 마디 먼저 굳히기를 못 쓴다
      const bool S = wi->e->ty->sg; typedef vector<char> Mask;   // Mask: 그 부분식을 더할 원소(상수 조건의 `? :`가 가른다). 빠진 원소는 0을 더한 것으로 둔다: 항의 자리가 다른 합과 맞는다(bundle)
      size_t n = 0; eachEl(arr->ty, av->g, [&](Value*, Value) { n++; return false; });
      auto each = [&](const Mask& m, auto&& fn) { size_t i = 0; eachEl(arr->ty, av->g, [&](Value* el, Value idx) { if (!m[i++]) return false; keep.set(el, std::move(idx), arr->ty->el->w); return fn(i - 1); }); };
      auto none = [](const Mask& m) { for (char c : m) if (c) return false; return true; };
      auto bin = [](BX* e, T a, T b) { return e->op == BO::Bin && (e->t == a || e->t == b) && e->k[0]->ty->bits() && e->k[1]->ty->bits(); };
      auto pm = [&](BX* e) { return bin(e, T::Plus, T::Minus); };
      auto un = [](BX* e) { return e->op == BO::Un && (e->t == T::Plus || e->t == T::Minus) && e->k[0]->ty->bits(); };
      auto kOf = [&](BX* e, const Mask& m, Vec& c) {   // e가 어느 원소에서나 같은(x, z 없는) 상수인가
        bool ok = true, got = false; each(m, [&](size_t) { if (hasRand(e)) return !(ok = false); BV t = ctx(e, W, S); if (t.x != LF || (got && t.b != c)) return !(ok = false); c = std::move(t.b); got = true; return false; });
        return ok; };
      auto mulK = [&](BX* e, const Mask& m, Vec& c) { if (!bin(e, T::Star, T::Star)) return -1; for (int q = 0; q < 2; q++) if (kOf(e->k[q], m, c)) return 1 - q; return -1; };   // 상수가 아닌 쪽
      auto pick = [&](BX* e, const Mask& m, Mask& yes, Mask& no) {   // 조건이 난수 없이 참이나 거짓으로 정해지는 `? :`: 원소를 두 갈래로 나눈다
        if (e->op != BO::Cond || !e->k[1]->ty->bits() || !e->k[2]->ty->bits()) return false;
        bool ok = true; yes.assign(n, 0); no.assign(n, 0);
        each(m, [&](size_t i) { if (hasRand(e->k[0])) return !(ok = false); B3 c = cond(e->k[0]); if (c.t == LT && c.f == LF) yes[i] = 1; else if (c.t == LF && c.f == LT) no[i] = 1; else return !(ok = false); return false; });
        return ok; };
      bool arith = false;   // 더하기·빼기·상수 배가 하나라도 있는가(없으면 전과 같은 꼴이라 그대로 둔다)
      vector<int> cnt(n, 0);   // 원소마다 그 원소를 더하는 난수가 든 잎의 수. 갈래가 다른 잎은 원소가 겹치지 않는다(`item.index % 2 ? item : -item`)
      std::function<void(BX*, const Mask&)> nrand = [&](BX* e, const Mask& m) {
        if (none(m)) return;
        if (pm(e)) { arith = true; nrand(e->k[0], m); nrand(e->k[1], m); return; } if (un(e)) { arith = true; nrand(e->k[0], m); return; }
        Vec c; if (int q = mulK(e, m, c); q >= 0) { arith = true; nrand(e->k[q], m); return; }
        Mask y, o; if (pick(e, m, y, o)) { nrand(e->k[1], y); nrand(e->k[2], o); return; }
        each(m, [&](size_t i) { if (hasRand(e)) cnt[i]++; return false; }); };
      // 계수를 위에서 내려보내며 편다: 잎의 항은 같은 계수끼리 한 트리에 모으고(`item.index % 4 == 0 ? item : item.index % 4 == 1 ? -item : item + 1`은 트리 둘: 계수 1과 -1), 상수는 K에 더한다. 결과는 Σ 계수·뿌리 + K
      struct Grp { Vec c; vector<Vec> ls; vector<vector<const SolveVar*>> lv; }; vector<Grp> gs; Vec K(W, LF);
      std::function<void(BX*, const Mask&, const Vec&)> go = [&](BX* e, const Mask& m, const Vec& c) {
        if (none(m)) return;
        if (pm(e)) { go(e->k[0], m, c); go(e->k[1], m, e->t == T::Plus ? c : negv(c)); return; }
        if (un(e)) { go(e->k[0], m, e->t == T::Minus ? negv(c) : c); return; }
        Vec k; if (int q = mulK(e, m, k); q >= 0) { go(e->k[q], m, mulv(c, k)); return; }
        Mask y, o; if (pick(e, m, y, o)) { go(e->k[1], y, c); go(e->k[2], o, c); return; }
        vector<Vec> ls(n, Vec(W, LF)); vector<vector<const SolveVar*>> lv(n); bool open = false;
        each(m, [&](size_t i) { Tr tr(*this); BV t = ctx(e, W, S); r.x = Or(r.x, t.x); open = open || !isK(t.b); ls[i] = std::move(t.b); lv[i] = tr.got; return false; });
        if (!open) { Vec a(W, LF); for (const Vec& t : ls) a = addv(a, t, LF); K = addv(K, mulv(a, c), LF); return; }   // 상수뿐인 잎: 트리를 만들지 않는다
        Grp* g = nullptr; for (Grp& h : gs) if (h.c == c) g = &h;
        if (!g) { gs.push_back({c, vector<Vec>(n, Vec(W, LF)), vector<vector<const SolveVar*>>(n)}); g = &gs.back(); }
        for (size_t i = 0; i < n; i++) if (m[i]) { g->ls[i] = g->ls[i] == Vec(W, LF) ? std::move(ls[i]) : addv(g->ls[i], ls[i], LF); g->lv[i].insert(g->lv[i].end(), lv[i].begin(), lv[i].end()); } };
      const Mask all(n, 1);
      if (n) nrand(wi->e, all);
      if (n && arith && *std::max_element(cnt.begin(), cnt.end()) == 1) {
        Vec one(W, LF); one[0] = LT; const Vec mone(W, LT); go(wi->e, all, one); bool first = true;
        for (Grp& g : gs) {
          fold(g.ls, g.lv, W, 0); const Vec& p = g.ls[0];
          if (first) r.b = g.c == one ? p : g.c == mone ? negv(p) : mulv(p, g.c);
          else r.b = g.c == one ? addv(r.b, p, LF) : g.c == mone ? addv(r.b, notv(p), LT) : addv(r.b, mulv(p, g.c), LF);
          first = false; }
        r.b = first ? K : K == Vec(W, LF) ? r.b : addv(r.b, K, LF); return r; } }
    eachEl(arr->ty, av->g, term);
    if (flat && kind == 0) { flat->done = true; for (size_t i = 0; i < ts.size(); i++) { flat->ts.push_back(std::move(ts[i])); flat->tv.push_back(std::move(tv[i])); } return r; }   // 항을 긴 식의 트리에 넘긴다(r에는 x만 담는다)
    fold(ts, tv, W, kind);
    if (!ts.empty()) r.b = std::move(ts[0]);
    return r; }
  void plusTerms(BX* b, vector<BX*>& out, vector<BX*>& neg, bool sub, bool s = false) {   // `+`, `-`(이항·단항)로 이은 식의 항들(왼쪽부터). 빼는 항은 neg에 담는다. 난수 변수가 없는 부분식은 한 항으로 둔다
    if (b->op == BO::Bin && (b->t == T::Plus || (sub && b->t == T::Minus)) && b->k[0]->ty->bits() && b->k[1]->ty->bits() && hasRand(b)) { plusTerms(b->k[0], out, neg, sub, s); plusTerms(b->k[1], out, neg, sub, s != (b->t == T::Minus)); }
    else if (sub && b->op == BO::Un && (b->t == T::Plus || b->t == T::Minus) && b->k[0]->ty->bits() && hasRand(b)) plusTerms(b->k[0], out, neg, sub, s != (b->t == T::Minus));
    else (s ? neg : out).push_back(b); }
  BV ctx(BX* b, u32 W, bool S) {
    if (b->op == BO::Unbased) { BV r; r.b.assign(W, b->n == 1 ? LT : LF); if (b->n > 1) { r.x = LT; sawX = true; } return r; }
    if (!hasRand(b)) { Value v; u32 o0 = gOob; exOf(b, W, S)->evv(f, v); if (gOob != o0) v.clear(); return konst(v, W, false); }   // 범위 밖 원소를 읽었으면 2-state여도 x다(해가 아니다)
    if (b->op == BO::Bin && b->k[0]->ty->bits() && b->k[1]->ty->bits()) {
      BX *l = b->k[0], *r = b->k[1];
      if (b->t == T::Plus || (b->t == T::Minus && !subOff())) {   // a + b + c + …: 항이 넷 이상이면 sum()처럼 둘씩 묶어 더한다(같은 문맥 폭의 덧셈은 묶는 순서와 상관없이 값이 같다, 11.6.1). 일렬로 더하면 값을 고를 때 원소 128개에서 호출당 30초가 걸렸다
        // 뺄셈이 끼면(a - b + c - d + …) 더하는 항과 빼는 항을 따로 묶어 트리 둘의 차로 둔다(2^W로 나눈 나머지에서 Σ± = Σ더하는 항 - Σ빼는 항). 항마다 부호를 바꿔 한 트리에 넣으면 항의 범위가 전파로 나오지 않는다(DESIGN.md "뺄셈이 낀 긴 식")
        vector<BX*> ad, ng; plusTerms(b, ad, ng, !subOff());
        if (ad.size() + ng.size() >= 4) {
          BV o; Vec pn[2];
          for (int q = 0; q < 2; q++) {
            Spill fl;
            for (BX* e : q ? ng : ad) {
              // 같은 폭의 sum()은 항들을 이 트리에 그대로 넣는다(`a.sum() - c.sum() - a[3]`: 합의 뿌리를 한 항으로 두면 그 범위가 전파로 나오지 않는다). 나눠 편 합(reduce의 go)은 한 항으로 남는다
              if (!ng.empty() && e->op == BO::Method && !isSize(e) && *e->name == "sum" && e->ty->bits() && e->ty->w == W && hasRand(e)) { Tr tr(*this); fl.done = false; flatOut = &fl; BV t = reduce(e); o.x = Or(o.x, t.x); if (!fl.done) { fl.ts.push_back(std::move(t.b)); fl.tv.push_back(tr.got); } continue; }
              Tr tr(*this); BV t = ctx(e, W, S); o.x = Or(o.x, t.x); fl.ts.push_back(std::move(t.b)); fl.tv.push_back(tr.got); }
            if (fl.ts.empty()) pn[q] = Vec(W, LF); else { fold(fl.ts, fl.tv, W, 0); pn[q] = std::move(fl.ts[0]); } }
          o.b = ng.empty() ? std::move(pn[0]) : ad.empty() ? negv(pn[1]) : addv(pn[0], notv(pn[1]), LT); return o; } }
      switch (b->t) {
        case T::Plus: case T::Minus: case T::Star: case T::Slash: case T::Percent: case T::And: case T::Or: case T::Xor: case T::Xnor: {
          BV x = ctx(l, W, S), y = ctx(r, W, S), o; o.x = Or(x.x, y.x); o.b.resize(W);
          switch (b->t) {
            case T::Plus: o.b = addv(x.b, y.b, LF); break; case T::Minus: o.b = addv(x.b, notv(y.b), LT); break; case T::Star: o.b = mulv(x.b, y.b); break;
            case T::Slash: case T::Percent: { Vec q, m; divmod(x.b, y.b, S, q, m); o.b = b->t == T::Slash ? q : m; o.x = Or(o.x, orv(y.b) ^ 1); break; }
            case T::And: for (u32 i = 0; i < W; i++) o.b[i] = And(x.b[i], y.b[i]); break; case T::Or: for (u32 i = 0; i < W; i++) o.b[i] = Or(x.b[i], y.b[i]); break;
            default: for (u32 i = 0; i < W; i++) o.b[i] = Xor(x.b[i], y.b[i]) ^ (b->t == T::Xnor ? 1 : 0); break; }
          return o; }
        case T::Shl: case T::Shr: case T::AShl: case T::AShr: { BV x = ctx(l, W, S), y = any(r), o; o.x = Or(x.x, y.x); o.b = shiftv(x.b, y.b, b->t == T::Shl || b->t == T::AShl, b->t == T::AShr && S); return o; }
        case T::StarStar: {
          // 지수의 비트마다 제곱을 곱한다. 음수 지수와 0의 음수 제곱(x)은 wv::pow와 같다 (표 11-4). 지수가 상태면 상수가 접혀 그 값만큼만 곱한다
          BV x = ctx(l, W, S), y = any(r), o; u32 yw = (u32)y.b.size(); bool ys = r->ty->sg, xs = S && l->ty->sg; Lit neg = ys ? y.b[yw - 1] : LF;
          u32 L = W > 2 ? W - 2 : W - 1; while (L < 6 && (1u << L) < W) L++;   // 2^i >= W이고 i >= W-2인 지수 비트 i: 밑의 2^i 제곱은 밑이 짝수면 0, 홀수면 1이다
          int top = -1; Lit hi = LF; for (u32 i = 0; i < yw; i++) { if (y.b[i] == LF) continue; if (i < L) top = (int)i; else hi = Or(hi, y.b[i]); }
          Vec res(W, LF), base = x.b; res[0] = LT; for (int i = 0; i <= top; i++) { if (y.b[i] != LF) res = muxv(y.b[i], mulv(res, base), res); if (i < top) base = mulv(base, base); }
          Lit kill = And(hi, x.b[0] ^ 1); for (Lit& q : res) q = And(q, kill ^ 1);
          o.x = Or(x.x, y.x);
          if (neg != LF) { Lit xz = orv(x.b) ^ 1, one = And(x.b[0], orv(Vec(x.b.begin() + 1, x.b.end())) ^ 1), m1 = xs ? andv(x.b) : LF; Vec nr(W, And(m1, y.b[0])); nr[0] = Or(one, m1); res = muxv(neg, nr, res); o.x = Or(o.x, And(neg, xz)); }
          if (o.x == LT) sawX = true; o.b = res; return o; }
        default: break; } }
    if (b->op == BO::Un && b->k[0]->ty->bits() && (b->t == T::Plus || b->t == T::Minus || b->t == T::Tilde)) { BV x = ctx(b->k[0], W, S); if (b->t == T::Minus) x.b = negv(x.b); else if (b->t == T::Tilde) x.b = notv(x.b); return x; }
    if (b->op == BO::Cond && b->k[1]->ty->bits() && b->k[2]->ty->bits()) { B3 c = cond(b->k[0]); BV x = ctx(b->k[1], W, S), y = ctx(b->k[2], W, S), o; o.b = muxv(c.t, x.b, y.b); o.x = Or(And(c.t ^ 1, c.f ^ 1), Mux(c.t, x.x, y.x)); return o; }
    return ext(self(b), W, S && b->ty->sg);
  }
  BV self(BX* b) {
    u32 w = b->ty->w;
    switch (b->op) {
      case BO::Bin: {
        T op = b->t; BX *l = b->k[0], *r = b->k[1]; if (op == T::AndAnd || op == T::OrOr || op == T::Arrow || op == T::Equiv) return bv(cond(b));
        if (!l->ty->bits() || !r->ty->bits()) throw Unsup{b->loc, "a comparison of values that are not integral"};
        u32 cw = std::max(l->ty->w, r->ty->w); bool cs = l->ty->sg && r->ty->sg; BV x = ctx(l, cw, cs), y; Lit o;
        if ((op == T::WildEq || op == T::WildNe) && !hasRand(r)) {   // 오른쪽의 x, z 비트는 비교하지 않는다 (11.4.6)
          Value v; u32 o0 = gOob; exOf(r, cw, cs)->evv(f, v); bool oob = gOob != o0; if (oob) sawX = true; if (v.k != VK::Int) throw Unsup{b->loc, "a comparison of values that are not integral"}; const u64* q = v.words(); u32 n = nW(v.w); o = LT;
          for (u32 i = 0; i < cw && v.w; i++) { u32 j = i < v.w ? i : v.w - 1; bool in = i < v.w || cs; if (in && (q[n + j / 64] >> (j % 64) & 1)) continue; o = And(o, x.b[i] ^ (in && (q[j / 64] >> (j % 64) & 1) ? 0 : 1)); }   // 폭이 모자란 값(빈 배열의 sum 등)은 문맥의 부호대로 늘린다
          BV res; res.b = {op == T::WildEq ? o : o ^ 1}; res.x = oob ? LT : x.x; return res; }   // 범위 밖을 읽은 2-state 값은 x여도 무엇과도 맞는 값이 아니다: 견준 결과가 x다(시뮬레이터는 0으로 읽으므로, 맞는다고 하면 푼 답이 제약을 지키지 않는다)
        y = ctx(r, cw, cs);
        switch (op) {
          case T::EqEq: case T::CaseEq: case T::WildEq: o = eqv(x.b, y.b); break; case T::NotEq: case T::CaseNe: case T::WildNe: o = eqv(x.b, y.b) ^ 1; break;
          case T::Lt: o = ltc(x.b, y.b, cs); break; case T::Ge: o = ltc(x.b, y.b, cs) ^ 1; break; case T::Gt: o = ltc(y.b, x.b, cs); break; case T::Le: o = ltc(y.b, x.b, cs) ^ 1; break;
          default: throw Unsup{b->loc, "this operator"}; }
        BV res; res.b = {o}; res.x = Or(x.x, y.x); return res; }
      case BO::Un: {
        if (b->t == T::Not) return bv(cond(b)); BV a = any(b->k[0]), res; res.x = a.x; Lit o;
        switch (b->t) { case T::And: o = andv(a.b); break; case T::Nand: o = andv(a.b) ^ 1; break; case T::Or: o = orv(a.b); break; case T::Nor: o = orv(a.b) ^ 1; break; case T::Xor: o = xorv(a.b); break; case T::Xnor: o = xorv(a.b) ^ 1; break; default: throw Unsup{b->loc, "this operator"}; }
        res.b = {o}; return res; }
      case BO::Sel: {
        if (gElab->isLv(b)) return ref(b); if (b->k.size() != 1) throw Unsup{b->loc, "an index"};
        BV a = any(b->k[0]), res; res.x = a.x; for (u32 i = 0; i < b->sw; i++) { i64 q = b->n + i; if (q < 0 || q >= (i64)a.b.size()) { res.b.push_back(LF); res.x = LT; } else res.b.push_back(a.b[(size_t)q]); } return res; }
      case BO::Concat: { BV res; for (size_t i = b->k.size(); i-- > 0;) { BX* k = b->k[i]; if (k->op == BO::Repl && !k->n) continue; BV q = any(k); res.b.insert(res.b.end(), q.b.begin(), q.b.end()); res.x = Or(res.x, q.x); } res.b.resize(w, LF); return res; }
      case BO::Repl: { BV q = any(b->k[0]), res; res.x = q.x; for (i64 i = 0; i < b->n; i++) res.b.insert(res.b.end(), q.b.begin(), q.b.end()); res.b.resize(w, LF); return res; }
      case BO::Conv: {
        BX* a = b->k[0]; const Type* ft = a->ty; if (!ft->bits() || !b->ty->bits() || a->op == BO::Stream) throw Unsup{b->loc, "a conversion of a value that is not integral"};
        if (b->flag) return ext(any(a), w, ft->sg); u32 W = std::max(w, ft->w); return ext(ctx(a, W, ft->sg), w, false); }
      case BO::Inside: {
        if (!b->flag) return bv(cond(b));
        BX *x = b->k[0], *arr = b->k[1]; if (hasRand(arr) || !x->ty->bits() || !arr->ty->el || !arr->ty->el->bits()) throw Unsup{b->loc, "'inside' with this array"};   // 배열의 원소 가운데 하나
        Value av; exOf(arr, 0, 3)->evv(f, av); u32 cw = std::max(x->ty->w, arr->ty->el->w); bool cs = x->ty->sg && arr->ty->el->sg; BV xv = ctx(x, cw, cs), res; Lit o = LF; if (av.k != VK::Agg) throw Unsup{b->loc, "'inside' with this array"};
        auto one = [&](const Value& e) { BV c = konst(e, cw, cs); o = Or(o, And(eqv(xv.b, c.b), c.x ^ 1)); };
        eachElem(av.g, one);
        res.b = {o}; res.x = xv.x; return res; }
      case BO::Sig: case BO::Local: case BO::Prop: case BO::Elem: case BO::Field: return ref(b);
      case BO::Sys: {
        if (sysGate(b)) { const string& n = *b->name; bool ones = n == "$countones", hot = n == "$onehot";
          BV a = any(b->k[0]), res; res.x = a.x; Vec cnt(32, LF); for (Lit l : a.b) { if (l == LF) continue; Vec one(32, LF); one[0] = l; cnt = addv(cnt, one, LF); }
          if (ones) { res.b = cnt; res.b.resize(w, LF); return res; }
          Lit hi = LF; for (size_t i = 1; i < cnt.size(); i++) hi = Or(hi, cnt[i]); res.b = {hot ? And(cnt[0], hi ^ 1) : hi ^ 1}; return res; }
        call(b, "this system function with an argument"); }
      case BO::Call: call(b, "a function call with an argument");
      case BO::Method: { if (!isSize(b)) return reduce(b); Value* v = arrOf(b->k[0]); SolveArr* a = v ? randArr(v) : nullptr; if (!a) throw Unsup{b->loc, "this method call on a value"}; return sizeBV(*a); }
      default: throw Unsup{b->loc, "this expression"};
    }
  }
  B3 cond(BX* b) {   // lowerBool. 왼쪽이 정해지면 오른쪽은 보지 않는다(18.5.13의 guard)
    if (!hasRand(b)) { u32 o0 = gOob; V2 v = exOf(b, 0, 2)->ev(f); if (v.b & 1 || gOob != o0) { sawX = true; return {LF, LF}; } return v.a & 1 ? B3{LT, LF} : B3{LF, LT}; }
    if (b->op == BO::Bin) {
      BX *l = b->k[0], *r = b->k[1];
      switch (b->t) {
        case T::AndAnd: { B3 x = cond(l); if (x.f == LT) return x; B3 y = cond(r); return {And(x.t, y.t), Or(x.f, y.f)}; }
        case T::OrOr: { B3 x = cond(l); if (x.t == LT) return x; B3 y = cond(r); return {Or(x.t, y.t), And(x.f, y.f)}; }
        case T::Arrow: { B3 x = cond(l); if (x.f == LT) return {LT, LF}; B3 y = cond(r); return {Or(x.f, y.t), And(x.t, y.f)}; }
        case T::Equiv: { B3 x = cond(l), y = cond(r); return {Or(And(x.t, y.t), And(x.f, y.f)), Or(And(x.t, y.f), And(x.f, y.t))}; }
        default: break; } }
    if (b->op == BO::Un && b->t == T::Not) { B3 c = cond(b->k[0]); return {c.f, c.t}; }
    if (b->op == BO::Inside && !b->flag) { B3 r{LF, LT}; for (size_t i = 1; i < b->k.size(); i++) { B3 c = cond(b->k[i]); r = {Or(r.t, c.t), And(r.f, c.f)}; } return r; }
    if (!b->ty->bits()) throw Unsup{b->loc, "a value that is not integral"};
    return b3(any(b));
  }

  // ---- 제약 항목: 성립하면 참인 리터럴
  bool once(SrcLoc l) { static std::set<std::pair<u32, u32>> told; return told.insert({l.file, l.line}).second; }   // 같은 줄의 경고는 한 번만
  Lit skip(const Unsup& u) { if (once(u.loc)) rtWarn(u.loc, "%s that depends on a random variable is not supported in a constraint yet; the constraint is ignored", u.what); return LT; }
  Lit all(const vector<CItem*>& v) { Lit r = LT; for (CItem* it : v) r = And(r, item(it)); return r; }
  Lit each(CItem* it, size_t k) {   // foreach: 지금 있는 원소마다 본문을 편다. 반복 변수는 상태다
    if (k == it->dims.size()) return all(it->a);
    FDim& d = it->dims[k]; if (!d.var) return each(it, k + 1);
    struct Keep { Signal* s; Value v; ~Keep() { s->v = std::move(v); } } keep{d.var, d.var->v};
    const Type* t = d.ty; Lit r = LT; auto one = [&](Value v) { d.var->v = std::move(v); r = And(r, each(it, k + 1)); };
    if (t->k == Type::Dyn || t->k == Type::Queue || t->k == Type::Assoc) {
      Value tmp; const Value* av = nullptr;
      if (gElab->isLv(d.arr)) { av = arrOf(d.arr); touch(av); } else { SoftNull soft; try { av = exOf(d.arr, 0, 3)->evp(f, tmp); } catch (NullSoft&) { av = nullptr; } }
      if (!av || av->k != VK::Agg) return r;
      if (t->k == Type::Assoc) { vector<Value> keys; for (auto& e : *av->g->m) keys.push_back(keyVal(e.first, t->key)); for (Value& kv : keys) one(std::move(kv)); }
      else { size_t n = av->g->size(); for (size_t i = 0; i < n; i++) one(Value::mkInt(32, i)); }
      return r; }
    i64 L = t->k == Type::Fixed || t->k == Type::PArray ? t->l : (i64)t->w - 1, R = t->k == Type::Fixed || t->k == Type::PArray ? t->r : 0;
    for (i64 i = L;; i += L <= R ? 1 : -1) { one(Value::mkInt(32, (u64)i)); if (i == R) break; }
    return r; }
  Lit uniq(CItem* it) {   // unique {…}: 모은 값이 서로 다르다 (18.5.5)
    vector<std::pair<BV, bool>> v;
    std::function<void(Value*, const Type*)> leaf = [&](Value* x, const Type* t) {
      if (t->bits()) { v.push_back({bvAt(x, 0, t->w), t->sg}); return; }
      if (!t->array() || x->k != VK::Agg) throw Unsup{it->loc, "this member of 'unique'"}; touch(x);
      eachElem(x->g, [&](Value& e) { leaf(&e, t->el); }); };
    for (BX* b : it->list) {
      if (b->ty->bits()) { v.push_back({any(b), b->ty->sg}); continue; }
      if (b->op == BO::Slice) {   // 배열의 한 구간
        Value* av = arrOf(b->k[0]); if (!av || av->k != VK::Agg || av->g->k == Agg::Assoc || b->k.size() == 2) throw Unsup{b->loc, "this member of 'unique'"}; touch(av);
        i64 lo = b->n, hi = b->n + (i64)b->sw - 1, n = (i64)av->g->size(); if (b->k.size() == 3 && (hasRand(b->k[1]) || hasRand(b->k[2]) || !stateIdx(b->k[1], lo) || !stateIdx(b->k[2], hi))) throw Unsup{b->loc, "this member of 'unique'"};
        for (i64 i = std::max<i64>(lo, 0); i <= hi && i < n; i++) leaf(&av->g->at((size_t)i), b->ty->el); continue; }
      Value* av = arrOf(b); if (!av) throw Unsup{b->loc, "this member of 'unique'"}; leaf(av, b->ty); }
    u32 mw = 0; for (auto& e : v) mw = std::max(mw, (u32)e.first.b.size()); if (mw < 31 && v.size() > (1ull << mw)) return LF;   // 값의 가짓수보다 많다
    int rec = -1; { bool ok = v.size() >= 4; for (auto& e : v) { if (e.first.b.size() != mw || e.first.x != LF) ok = false; for (Lit l : e.first.b) if (l <= 1) ok = false; } if (ok) { usets.push_back({}); rec = (int)usets.size() - 1; for (auto& e : v) usets.back().leaf.push_back(e.first.b); } }
    Lit r = LT;
    for (size_t i = 0; i < v.size(); i++) for (size_t j = i + 1; j < v.size(); j++) {
      u32 W = (u32)std::max(v[i].first.b.size(), v[j].first.b.size()); bool sg = v[i].second && v[j].second; BV a = ext(v[i].first, W, sg), c = ext(v[j].first, W, sg);
      r = And(r, And(eqv(a.b, c.b) ^ 1, Or(a.x, c.x) ^ 1)); }
    if (rec >= 0) usets[(size_t)rec].on = r;
    return r; }
  void under(Value* v, const Loc* part, vector<SolveVar*>& out) {   // 자리 v(집합체면 그 안)의 난수 변수
    auto it = at.find(v); if (it != at.end()) for (int i : it->second) { SolveVar& q = vars[(size_t)i]; if (overlaps(part, q)) out.push_back(&q); }
    if (v->k == VK::Agg) eachElem(v->g, [&](Value& e) { under(&e, nullptr, out); }); }
  void named(BX* b, vector<SolveVar*>& out) {   // solve-before와 disable soft에 적은 변수
    if (walked(b)) throw Unsup{b->loc, "a variable selected by an index"}; Loc L; if (!locOf(b, L) || !L.v) return; touch(L.v); under(L.v, L.part ? &L : nullptr, out); }
  Lit distItem(CItem* it) {   // e dist {…} (18.5.4): 가중치가 0보다 큰 항목 가운데 하나에 든다. 어느 항목을 고를지는 값을 고르기 전에 가중치대로 정한다(sample)
    DistC d; Lit any = LF; u32 ew = it->e->ty->w; bool es = it->e->ty->sg;
    for (DItem& x : it->dist) {
      double w = 1, n = 1;
      if (x.wt) {
        if (hasRand(x.wt)) throw Unsup{it->loc, "a weight of 'dist'"}; Value wv; exOf(x.wt, 0, 3)->evv(f, wv);
        if (wv.k != VK::Int || wv.hasX()) { sawX = true; w = 0; } else if (x.wt->ty->sg && wv.toI64(true) < 0) { if (once(it->loc)) rtWarn(it->loc, "a negative 'dist' weight is treated as 0"); w = 0; } else w = wv.w <= 64 ? (double)wv.a : 1e30; }
      if (x.range && x.per) {   // [lo:hi] := w 는 값마다 w
        i64 lo = 0, hi = 0; bool ok = true;
        if (x.lo) ok = !hasRand(x.lo) && stateIdx(x.lo, lo); else lo = es ? (ew >= 64 ? INT64_MIN : -(1ll << (ew - 1))) : 0;
        if (ok) { if (x.hi) ok = !hasRand(x.hi) && stateIdx(x.hi, hi); else hi = es ? (ew >= 64 ? INT64_MAX : (1ll << (ew - 1)) - 1) : ew >= 63 ? INT64_MAX : (1ll << ew) - 1; }
        if (ok) n = hi >= lo ? (double)hi - (double)lo + 1 : 0; }
      Lit m = LT; if (x.in) { B3 c = cond(x.in); m = x.dflt ? c.f : c.t; }   // default는 다른 어느 항목에도 없는 값. default뿐이면 아무 값이나
      w *= n; if (w > 0) any = Or(any, m); else m = LF;
      d.m.push_back(m); d.w.push_back(w); }
    for (Lit e : esc) for (Lit& m : d.m) if (m != LF) m = Or(m, e);
    dists.push_back(std::move(d)); return any; }
  Lit plain(CItem* it) {
    if (it->k == ConsItem::Foreach) return each(it, 0);
    if (it->k == ConsItem::Unique) return uniq(it);
    if (!it->dist.empty()) return distItem(it);
    B3 g = cond(it->e); if (it->k == ConsItem::ExprC) return g.t;
    size_t mark = esc.size(); Lit a = LT, e = LT;
    if (g.f != LT) { esc.push_back(g.f); a = all(it->a); esc.resize(mark); } if (it->k != ConsItem::IfElse) return Or(g.f, a);   // e -> {a}
    if (g.t != LT) { esc.push_back(g.t); e = all(it->b); esc.resize(mark); } return And(Or(g.f, a), Or(g.t, e));              // if (e) {a} else {b}
  }
  Lit item(CItem* it) {
    size_t mark = esc.size();
    try {
      if (it->k == ConsItem::Solve) { bloc = it->loc; befores.emplace_back(); for (BX* b : it->list) named(b, befores.back().first); for (BX* b : it->list2) named(b, befores.back().second); return LT; }
      if (it->k == ConsItem::DisableSoft) {   // 조건이 난수면 버릴지 말지를 풀기 전에 알 수 없다
        if (!esc.empty()) throw Unsup{it->loc, "'disable soft' under a condition"};
        vector<SolveVar*> vs; named(it->e, vs); softs.push_back({LT, grp, seq++, true, {vs.begin(), vs.end()}}); return LT; }
      if (!it->soft) return plain(it);
      Tr tr(*this); Lit l = plain(it); for (Lit e : esc) l = Or(l, e); softs.push_back({l, grp, seq++, false, tr.got}); return LT;
    } catch (Unsup& u) { esc.resize(mark); return skip(u); } catch (Defer&) { esc.resize(mark); return LT; } catch (Wait& w) { esc.resize(mark); waited(it, w.from); return LT; }
  }

  // ---- 값 고르기
  static bool bitOf(const Value& c, u32 i) { return c.words()[i / 64] >> (i % 64) & 1; }
  static void setBit(Value& c, u32 i) { c.words()[i / 64] |= 1ull << (i % 64); }
  Value valOf(const SolveVar& v) {   // 마지막으로 풀린 답에서의 값. 단위 절로 이미 정해진 비트는 풀린 적이 없을 수 있으니(혼자인 1비트 변수) 그 값을 쓴다
    Value c = Value::mkInt(v.w, 0); for (u32 i = 0; i < v.w; i++) { int fx = sat.fixed(v.bits[i]); if (fx >= 0 ? fx != 0 : sat.val(v.bits[i])) setBit(c, i); } return c; }
  // 변수마다 그 변수가 든 묶음(scope)만 푼다. 다른 묶음의 변수와는 제약으로 이어져 있지 않다
  std::unordered_map<int, vector<int>> scopes;
  std::unordered_map<int, vector<SolveVar*>> members;   // 묶음마다 그 안의 난수 변수(비트가 다 정해진 것은 뺀다)
  void prune(vector<int>& s) { s.erase(std::remove_if(s.begin(), s.end(), [&](int x) { return sat.fixed(2 * x) >= 0; }), s.end()); }   // 정해진 변수는 더 풀 것이 없다
  static int openBit(const Sat& s, const SolveVar& v) { for (u32 i = 0; i < v.w; i++) if (s.fixed(v.bits[i]) < 0) return (int)i; return -1; }
  // 변수를 굳힌 뒤에 그 묶음을 다시 나눈다. 풀이 한 번은 묶음의 크기에 비례하므로, 큰 배열의 사슬(a[i] >= a[i-1])에서 원소를 굳힐 때마다 묶음이 갈라져 원소 수의 제곱이던 시간이 준다
  // 한 변수의 비트는 절로 이어져 있지 않아도 한 묶음에 둔다(후보 값을 가정으로 넣을 때 그 비트가 모두 풀려야 한다). 갈라진 묶음의 답은 지난 답 그대로다
  // 다시 나눠도 갈라지지 않는 묶음(unique, sum: 모든 원소가 서로 이어져 있다)에서는 헛일이고 풀이 한 번만큼 든다. 갈라지지 않았으면 다음에는 굳힌 변수 2, 4, 8, …개를 건너뛰고 나서 다시 본다
  std::unordered_map<int, std::pair<u32, u32>> whole;   // 묶음마다 (건너뛸 횟수, 지난번에 건너뛴 횟수)
  void resplit(int key) {
    auto it = scopes.find(key); if (it == scopes.end() || it->second.size() < NodeMin) return;   // 작은 묶음은 풀이가 싸서 나누는 일이 더 든다
    auto im = members.find(key); u32 left = 0; if (im != members.end()) for (SolveVar* v : im->second) if (!v->solved && ++left >= 2) break;
    if (left < 2) return;   // 남은 변수가 하나면 갈라져도 풀이 몇 번을 아낄 뿐이다
    auto iw = whole.find(key); u32 back = 0; if (iw != whole.end()) { if (iw->second.first) { iw->second.first--; return; } back = iw->second.second; whole.erase(iw); }
    vector<int> old = std::move(it->second); scopes.erase(it); vector<SolveVar*> vs; if (im != members.end()) { vs = std::move(im->second); members.erase(im); }
    prune(old); const bool hs = hardScope.erase(key) != 0;
    sat.split(old);
    for (SolveVar* v : vs) { int f = -1; for (u32 i = 0; i < v->w; i++) if (sat.fixed(v->bits[i]) < 0) { if (f < 0) f = (int)i; else sat.link(v->bits[(size_t)f], v->bits[i]); } }
    for (int x : old) { int g = sat.group(2 * x); scopes[g].push_back(x); if (hs) hardScope.insert(g); }
    if (!old.empty()) { int k = sat.group(2 * old[0]); if (scopes[k].size() == old.size()) { back = back ? 2 * back : 1; whole[k] = {back, back}; } }
    for (SolveVar* v : vs) { int f = openBit(sat, *v); if (f >= 0) members[sat.group(v->bits[(size_t)f])].push_back(v); } }
  // 값을 고르는 중의 풀이는 오래 끌지 않는다. 변수 하나에 쓰는 conflict가 한도(stop)를 넘으면 hard: 더 뽑아 보지 않고 풀이기가 찾은 답을 쓴다
  bool hard = false; u64 stop = 0;
  int quick(const vector<int>& as, const vector<int>& scope) {
    if (sat.conflicts >= stop) { hard = true; return -1; }
    u64 lim = sat.limit; sat.limit = stop - sat.conflicts; int r = sat.solve(as, scope); sat.limit = lim; if (r < 0) hard = true; return r; }
  void aim(const SolveVar& v, const Value& c, u32 n) {   // 다음 풀이가 v의 아래 n비트를 윗자리부터, c의 비트 쪽으로 먼저 결정하게 한다. 답이 c에 가까워져 walk가 다시 풀 일이 준다
    for (u32 i = 0; i < n; i++) { Lit l = v.bits[i]; if (sat.fixed(l) < 0) sat.hint(bitOf(c, i) ? l : l ^ 1, 1e12 + i); } }
  void aim(const Vec& b, u64 c, u32 n, double p = 1e12) { for (u32 i = 0; i < n; i++) if (sat.fixed(b[i]) < 0) sat.hint(c >> i & 1 ? b[i] : b[i] ^ 1, p + i); }   // 비트 b(64비트 이하)에 같은 일을 한다
  int tryTop(const SolveVar& v, const Value& c, u32 k, const vector<int>& scope, bool high = false) {   // v의 k번째부터 위의 비트가 c와 같게 풀리는가. high: 값 전체를 넣어 볼 때(k == 0) 결정 방향을 큰 값 쪽으로 둔다(마디를 고를 때)
    vector<int> as; for (u32 i = v.w; i-- > k;) { Lit l = v.bits[i]; bool want = bitOf(c, i); int fx = sat.fixed(l); if (fx >= 0) { if ((fx != 0) != want) return 0; continue; } as.push_back(want ? l : l ^ 1); }
    if (k) aim(v, c, k); else if (high) sat.shuffle(scope, 2); return quick(as, scope); }
  int tryVal(const SolveVar& v, const Value& c, const vector<int>& scope, bool high = false) { return tryTop(v, c, 0, scope, high); }   // v == c로 풀리는가
  // c 쪽으로 내려간다: k번째부터 위는 c와 같고(방금 tryTop이 그렇게 풀었다), 그 아래는 윗자리부터 c의 비트로 풀리면 그것을, 아니면 반대를 고른다. 끝나면 마지막 답이 그 값이다
  // lo, hi(가장 작은 해와 큰 해)를 알면 그 밖으로 나가는 쪽은 묻지 않는다: "hi보다 큰 해는 없다"를 풀이기가 증명하는 것은 나눗셈에서 아주 느리다. tl, th: 지금까지 고른 윗부분이 lo, hi의 것과 같다
  Value walk(const SolveVar& v, const Value& c, u32 k, const vector<int>& scope, const Value* lo = nullptr, const Value* hi = nullptr) {
    Value r = Value::mkInt(v.w, 0); vector<int> as; bool tl = true, th = true;
    for (u32 i = v.w; i-- > 0;) {
      Lit l = v.bits[i]; bool want = bitOf(c, i), got, lb = lo && bitOf(*lo, i), hb = lo && bitOf(*hi, i); int fx = sat.fixed(l);
      if (lo) { if (tl && th) { if (lb == hb) want = lb; } else if (th) { if (!hb) want = false; } else if (tl) { if (lb) want = true; } }
      if (fx >= 0) got = fx != 0;
      else if (i >= k) { as.push_back(want ? l : l ^ 1); got = want; }
      else if (hard) got = sat.val(l);
      else { as.push_back(want ? l : l ^ 1); got = want; if (sat.val(l) != want) { aim(v, c, i); if (quick(as, scope) != 1) { as.back() ^= 1; got = !want; } } }   // 풀리지 않으면(한도를 넘겨도) 지난 답이 반대쪽의 증인이다
      tl = tl && got == lb; th = th && got == hb;
      if (got) setBit(r, i); }
    return r; }
  Value bound(const SolveVar& v, bool mx, const vector<int>& scope) {   // 지금 가질 수 있는 가장 큰(작은) 값
    Value c = Value::mkInt(v.w, 0); for (u32 i = 0; i < v.w; i++) if (mx != (v.ty->sg && i + 1 == v.w)) setBit(c, i);
    return walk(v, c, v.w, scope); }
  // 드문드문한 해: 후보 c의 윗부분만 맞추고 아래 k비트(2, 4, 8, …)는 풀이기에 맡겨, 풀리는 가장 작은 토막 안에서 c에 가장 가까운 쪽으로 내려간다. top: c가 자유로운 비트 수(그 위는 이미 같다)
  // 어느 토막도 안 풀리면 해가 아주 드문 것이다({1, 9, 1 << 20}). 그때는 c 쪽이 아니라 비트마다 고르게 뽑은 쪽으로 내려간다: 구간에서 뽑은 c는 윗자리가 치우쳐 늘 같은 해로 간다
  bool near(SolveVar& v, Value c, u32 top, const vector<int>& scope, const Value& lo, const Value& hi) {
    for (u32 k = 2; k < top; k *= 2) {
      int r = tryTop(v, c, k, scope); if (r < 0) return false;
      if (r == 1) { fix(v, walk(v, c, k, scope)); return true; } }
    for (u32 i = 0; i < top; i++) if ((rnd64() & 1) != bitOf(c, i)) c.words()[i / 64] ^= 1ull << (i % 64);
    fix(v, walk(v, c, top, scope, &lo, &hi)); return true; }
  void fix(SolveVar& v, const Value& c) { for (u32 i = 0; i < v.w; i++) sat.add({bitOf(c, i) ? v.bits[i] : v.bits[i] ^ 1}); v.out = c; v.solved = true; }
  Value cand(const SolveVar& v) {   // 제약이 없을 때 고를 값
    if (v.ty->k == Type::Enum && !v.ty->en.empty()) return v.ty->en[rnd64() % v.ty->en.size()].v;
    Value c = Value::mkInt(v.w, 0); u64* q = c.words(); u32 n = nW(v.w); for (u32 i = 0; i < n; i++) q[i] = rnd64(); q[n - 1] &= topMask(v.w);
    for (u32 i = 0; i < v.w; i++) { int fx = sat.fixed(v.bits[i]); if (fx >= 0) q[i / 64] = (q[i / 64] & ~(1ull << (i % 64))) | (u64)(fx != 0) << (i % 64); }   // 이미 정해진 비트(x < 1000의 윗자리)는 그 값으로: 헛된 후보가 준다
    return c; }
#ifndef CONS_LAZY_MIN
#define CONS_LAZY_MIN 512
#endif
  enum { LazyMin = CONS_LAZY_MIN };   // SAT 변수가 이보다 적은 묶음은 범위를 미리 보지 않고 확인도 미루지 않는다: 풀이가 싸서 범위를 보는 전파 64번이 더 든다. 검증용 빌드는 0으로 둔다
  enum { SizeCap = 10000 };   // 위쪽이 열린 크기 제약(size() > 3)이 큰 배열을 만들지 않도록, 크기는 가능한 가장 작은 값과 이 값 사이에서 고른다
  bool pick(SolveVar& v, bool size, bool may) {
    int f = openBit(sat, v); if (f < 0) { fix(v, valOf(v)); return true; }   // 비트가 다 정해졌다
    int key = sat.group(v.bits[(size_t)f]); bool lz = false, r = pick1(v, size, may, key, scopes[key], lz); if (r && !lz) resplit(key); return r; }
  // 확인을 미루는 값 고르기(DESIGN.md "확인 미루기"): 후보를 전파만으로 본 범위 안에서 뽑고, 그 후보가 전파에서 충돌하지 않으면 풀어 보지 않고 굳힌다. 그 묶음의 지난 답은 낡은 것이 되므로(stale) 답을 읽는 길(walk, bound, 묶음 나누기)로 가기 전과 끝에 한 번 풀어 확인한다
  // 그 확인이 실패하면(전파로는 드러나지 않는 막다른 값을 골랐다) lazyBad: sample이 4를 돌려주고 solveCons가 이 방식을 끄고 처음부터 다시 푼다
  // 이 방식에서는 값을 고르기 전의 첫 풀이도 미룬다(virgin: 아직 한 번도 풀지 않은 묶음). 사슬처럼 모든 변수가 전파만으로 정해지면 풀이를 한 번도 하지 않는다
  // 미룬 값이 없는 묶음의 첫 풀이가 실패하면 그것이 진짜 결과다(firstFail: 0은 풀 수 없음, -1은 포기). 미룬 값이 있으면 그 값 탓일 수 있으니 한도를 낮게 두고, 실패하면 다시 푼다
  bool lazy = false, lazyBad = false; int firstFail = 1; std::unordered_set<int> stale, virgin, hardScope;   // hardScope: tough 회로가 든 묶음(나뉘면 그 조각들도)
  // 같은 문제도 처음 고른 결정 순서에 따라 conflict 수가 수십 배 다르다(x % y == k: 보통 수백, 가끔 2만). 한도를 작게 시작해, 넘으면 순서를 새로 섞고 한도를 두 배로 늘려 다시 푼다(배운 절은 남는다)
  // 준비된 합이 든 묶음(big)은 처음부터 큰 값 쪽으로 결정한다: 구간의 절 덕에 충돌 없이 풀린다. cap: 한도가 이것을 넘으면 그만둔다(-1). 0이면 풀이기의 한도까지
  int firstSolve(const vector<int>& scope, bool big, u64 cap, bool keep = false) {   // keep: 첫 시도는 섞지 않고 지난 답의 방향 그대로 푼다
    u64 lim = sat.limit; int r = -1;
    for (u64 l = 500; r < 0; l *= 2) { if (cap && l > cap) break; if (!keep || l > 500) sat.shuffle(scope, l == 500 && big ? 2 : l == 1000); sat.limit = std::min(l, lim); r = sat.solve({}, scope); if (l >= lim) break; }
    sat.limit = lim; return r; }
  bool fresh(int key, vector<int>& scope) {   // 낡았거나 풀린 적 없는 묶음을 풀어 답을 새로 둔다. 풀리지 않으면(한도를 넘겨도) false
    bool first = virgin.erase(key) != 0, dirty = stale.erase(key) != 0;
    if (dirty) prune(scope);   // 미룬 값이 없는 묶음의 첫 풀이는 전과 똑같이 한다(정해진 변수를 빼면 섞는 난수가 달라진다)
    if (scope.empty() || !sat.ok) return sat.ok;   // 변수가 다 정해졌다: 전파가 충돌 없이 끝났으니 그것이 답이다
    int r = firstSolve(scope, false, dirty ? 500 : 0, !first); if (r != 1 && !dirty) firstFail = r;
    return r == 1; }
  bool passes(const SolveVar& v, const Value& c) {   // v == c를 넣고 전파해도 충돌이 없다
    vector<int> want; for (u32 i = v.w; i-- > 0;) want.push_back(bitOf(c, i) ? v.bits[i] : v.bits[i] ^ 1);
    return sat.fits(want); }
  // 전파만으로 본 v의 가장 작은 값과 큰 값(Sat::probe). 해는 모두 그 사이에 있다(사이의 값이 다 해인 것은 아니다). 풀이를 하지 않아 bound보다 훨씬 싸다
  void span(const SolveVar& v, Value& lo, Value& hi) {
    for (int mx = 0; mx < 2; mx++) { Value& r = mx ? hi : lo; r = Value::mkInt(v.w, 0); probeEnd(v.bits, v.ty->sg, mx != 0, [&](u32 i) { setBit(r, i); }); } }
  // 비트 b(부호 sg)의 값을 윗자리부터 가장 작은(mx면 큰) 쪽으로 넣어 보고(Sat::probe) 1이 된 자리마다 set(i)를 부른다
  vector<int> pwant; vector<char> pgot;
  template <class F> void probeEnd(const Vec& b, bool sg, bool mx, F&& set) {
    const u32 w = (u32)b.size(); pwant.resize(w);
    auto one = [&](u32 i) { return mx != (sg && i + 1 == w); };
    for (u32 k = 0; k < w; k++) { u32 i = w - 1 - k; pwant[k] = one(i) ? b[i] : b[i] ^ 1; }
    sat.probe(pwant, pgot);
    for (u32 k = 0; k < w; k++) { u32 i = w - 1 - k; if (pgot[k] ? one(i) : !one(i)) set(i); } }
  u64 probeEnd(const Vec& b, bool sg, bool mx) { u64 r = 0; probeEnd(b, sg, mx, [&](u32 i) { r |= 1ull << i; }); return r; }   // 64비트 이하
  // 순서 그래프(DESIGN.md "확인 미루기"의 "자리 세기"): 늘 참이거나 늘 거짓으로 정해진 견주기(a < b, a <= b)를 변으로 둔다. 마디는 난수 변수 전체(폭과 부호가 견주기와 같은 것)나 상수다
  // 엄격한 사슬(a[i] > a[i-1])에서 굳은 두 이웃 사이에 원소가 m개 남았으면 그 사이의 값은 이웃에서 자기까지의 원소 수만큼 떨어져 있어야 한다. 전파는 이것을 세지 못해 자리가 모자란 값을 받고, 끝의 확인이 실패해 호출을 통째로 다시 풀었다
  struct ONode { SolveVar* v; u64 c; vector<std::pair<int, int>> in, out; };   // c: 상수의 값(부호가 있으면 맨 위 비트를 뒤집어 순서대로 둔 것). in, out: (마디, 엄격하면 1)
  vector<ONode> ond; std::unordered_map<const SolveVar*, int> onOf; vector<u64> odist; vector<u32> ostamp; u32 ocur = 0;
  void orderGraph() {
    auto fixedOf = [&](const Cmp& c) { return c.o == LT ? 1 : c.o == LF ? 0 : sat.fixed(c.o); };   // 견주기의 정해진 결과(조건에 따라 달라지면 -1)
    bool strict = false; for (const Cmp& c : cmps) if (fixedOf(c) == 1) { strict = true; break; }
    if (!strict) return;   // 엄격한 견주기가 없으면 전파가 보는 범위와 같다
    std::unordered_map<Lit, SolveVar*> byBit; for (SolveVar& v : vars) if (!v.bits.empty() && v.w <= 64) byBit[v.bits[0]] = &v;
    auto node = [&](const Vec& x, bool sg) -> int {
      bool cst = true; u64 c = 0; for (size_t i = 0; i < x.size() && cst; i++) { if (x[i] > 1) cst = false; else if (x[i] == LT) c |= 1ull << i; }
      if (cst) { ond.push_back({nullptr, c ^ (sg ? 1ull << (x.size() - 1) : 0), {}, {}}); return (int)ond.size() - 1; }
      auto it = byBit.find(x[0]); if (it == byBit.end()) return -1;
      SolveVar* v = it->second; if (v->w != x.size() || v->ty->sg != sg || v->bits != x) return -1;   // 늘리거나 자른 값, 부호가 다른 견주기는 보지 않는다
      auto f = onOf.find(v); if (f != onOf.end()) return f->second;
      ond.push_back({v, 0, {}, {}}); return onOf[v] = (int)ond.size() - 1; };
    for (const Cmp& c : cmps) {
      int fx = fixedOf(c); if (fx < 0) continue;   // 조건에 따라 달라지는 견주기
      int a = node(c.a, c.sg); if (a < 0) continue; int b = node(c.b, c.sg); if (b < 0 || a == b || (!ond[(size_t)a].v && !ond[(size_t)b].v)) continue;
      if (fx) { ond[(size_t)a].out.push_back({b, 1}); ond[(size_t)b].in.push_back({a, 1}); }   // a < b
      else { ond[(size_t)b].out.push_back({a, 0}); ond[(size_t)a].in.push_back({b, 0}); } }      // b <= a
    odist.assign(ond.size(), 0); ostamp.assign(ond.size(), 0); }
  // 그래프로 본 v의 범위로 [lo, hi]를 좁힌다: 아래쪽은 "굳은 마디(나 상수, 형의 가장 작은 값) + 거기서 v까지 엄격한 변의 수"의 최대, 위쪽도 같다. 해는 모두 그 안에 있으므로 뽑히는 분포는 그대로고 막다른 후보만 준다
  // 굳은 값끼리 이미 어긋나 있으면(자리가 없다) 좁히지 않는다: 뒤의 확인이 실패해 다시 푼다. 일은 마디 수의 4배까지만 한다(그때까지 찾은 한계도 맞는 한계다)
  void tighten(const SolveVar& v, Value& lo, Value& hi) {
    auto it = onOf.find(&v); if (it == onOf.end()) return;   // 그래프에 없는 변수(64비트를 넘는 것, 그래프를 만들지 않은 호출)는 그대로 둔다
    const u64 M = maskW(v.w), bias = v.ty->sg ? 1ull << (v.w - 1) : 0; u64 L = lo.a ^ bias, H = hi.a ^ bias; bool dead = false;
    vector<std::pair<int, u64>> st;
    for (int up = 0; up < 2; up++) {
      ocur++; st.assign(1, {it->second, 0}); ostamp[(size_t)it->second] = ocur; odist[(size_t)it->second] = 0;
      for (size_t work = 0, cap = 4 * ond.size() + 64; !st.empty() && work < cap; work++) {
        auto [n, d] = st.back(); st.pop_back(); if (odist[(size_t)n] > d) continue;   // 더 긴 길로 이미 다시 넣었다
        for (auto& e : up ? ond[(size_t)n].out : ond[(size_t)n].in) {
          const ONode& p = ond[(size_t)e.first]; const u64 nd = d + (u64)e.second; const bool known = !p.v || p.v->solved || openBit(sat, *p.v) < 0;   // 전파로 값이 다 정해진 변수(a[0] == k)도 굳은 것이다
          const u64 base = !known ? (up ? M : 0) : p.v ? ((p.v->solved ? p.v->out.a : valOf(*p.v).a) ^ bias) & M : p.c;
          if (up) { if (base < nd) { dead = true; continue; } H = std::min(H, base - nd); } else { if (nd > M - base) { dead = true; continue; } L = std::max(L, base + nd); }
          if (!known && (ostamp[(size_t)e.first] != ocur || nd > odist[(size_t)e.first])) { ostamp[(size_t)e.first] = ocur; odist[(size_t)e.first] = nd; st.push_back({e.first, nd}); } } } }
    if (dead || L > H) return;
    lo.a = L ^ bias; hi.a = H ^ bias; }
  bool agrees(const SolveVar& v, const Value& c) { for (u32 i = 0; i < v.w; i++) { int fx = sat.fixed(v.bits[i]); if (fx >= 0 && (fx != 0) != bitOf(c, i)) return false; } return true; }   // 이미 정해진 비트와 어긋나지 않는다
  bool pick1(SolveVar& v, bool size, bool may, int key, vector<int>& scope, bool& lz) {   // may: 후보를 넣어 보는 것부터 어려우면(x % y == k의 x: 약수를 찾아야 한다) 정하지 않고 false. 다른 변수를 먼저 정하면 쉬워진다. lz: 확인을 미루고 굳혔다(묶음을 나누지 않는다)
    Value lo, hi;
    auto draw = [&] {
        // [lo, hi]에서 고른다. 64비트가 넘으면 lo와 hi가 같은 윗부분만 맞춘다
      Value c = Value::mkInt(v.w, 0);
      if (v.w <= 64) { u64 bias = v.ty->sg ? 1ull << (v.w - 1) : 0, a = lo.a ^ bias, z = hi.a ^ bias, span = z - a + 1, r = rnd64(); c.a = ((span ? a + r % span : r) ^ bias) & maskW(v.w); }
      else { bool diff = false; for (u32 i = v.w; i-- > 0;) { diff = diff || bitOf(lo, i) != bitOf(hi, i); if (diff ? rnd64() & 1 : bitOf(lo, i)) setBit(c, i); } }
      return c; };
    // 확인 미루기: 전파만으로 범위를 보고(span) 후보를 그 안에서 뽑아, 전파에서 충돌하지 않으면 풀지 않고 굳힌다. 해는 모두 그 범위 안에 있으므로 뽑히는 분포는 전 범위에서 뽑을 때와 같고 헛된 후보만 준다
    // 범위가 "정해지지 않은 비트의 모든 값"보다 좁지 않으면 전처럼 그 비트를 고르게 뽑는다(cand). 범위가 넓은 사슬(a[i] >= a[i-1], 32비트)은 이웃이 굳어도 윗자리가 정해지지 않아 전 범위의 후보가 거의 다 실패했다
    bool tried = false;   // 미루는 후보 셋이 전파에서 충돌했다: 풀이로 넣어 보는 후보 셋은 건너뛴다
    if (lazy && !size && !v.cyc && scope.size() >= LazyMin && !hardScope.count(key)) {
      u32 fr = 0; for (u32 i = 0; i < v.w; i++) fr += sat.fixed(v.bits[i]) < 0;
      span(v, lo, hi); tighten(v, lo, hi); bool narrow = true;
      if (v.w <= 64) { u64 bias = v.ty->sg ? 1ull << (v.w - 1) : 0, sp = (hi.a ^ bias) - (lo.a ^ bias) + 1; narrow = sp && (fr >= 64 || sp < 1ull << fr); }
      for (int t = 0, n = 0; t < 3 && n < 24; n++) { Value c = narrow ? draw() : cand(v); if (narrow && !agrees(v, c)) continue; t++; if (passes(v, c)) { fix(v, c); stale.insert(key); lz = true; if (!sat.ok) lazyBad = true; return true; } }
      tried = true; }
    if ((stale.count(key) || virgin.count(key)) && !fresh(key, scope)) { lazyBad = true; return true; }
    prune(scope);
    const u64 budget = v.at ? 500 : 100;   // 정렬된 쪽의 변수(sortedView)는 값이 고른지보다 빨리 정해지는 것이 중요하다
    focus(v);
    u64 from = sat.conflicts; hard = false; stop = from + (may ? budget / 5 : budget);
    for (int t = 0; t < 3 && !hard && !size && !tried; t++) { Value c; if (!permCand(v, c)) c = cand(v); if (tryVal(v, c, scope) == 1) { fix(v, c); return true; } }
    if (may) { if (hard) return false; stop = from + budget; }
    lo = bound(v, false, scope); hi = bound(v, true, scope);
    if (size && !hard && hi.a > SizeCap) hi = Value::mkInt(32, std::max<u64>(lo.a, SizeCap));
    u32 top = 0; for (u32 i = 0; i < v.w; i++) if (bitOf(lo, i) != bitOf(hi, i)) top = i + 1;
    const bool same = !top;
    for (int t = 0; t < 8 && !same && !hard; t++) { Value c = draw(); if (tryVal(v, c, scope) == 1) { fix(v, c); return true; } }
    if (!same && !hard && !size && near(v, draw(), top, scope, lo, hi)) return true;   // 구간 안에서도 드물면 토막을 골라 그 안에서 정한다
    if (size && !hard && tryVal(v, lo, scope) == 1) { fix(v, lo); return true; }   // 크기는 가장 작은 값으로
    if (!same || hard) { sat.shuffle(scope); stop = sat.conflicts + budget; quick({}, scope); }   // 그래도 없으면 풀이기가 찾은 답을 쓴다(실패하면 지난 답이 그대로 남아 있다)
    fix(v, valOf(v)); return true; }
  // 큰 합의 마디를 원소보다 먼저 굳힌다(DESIGN.md "마디 먼저 굳히기"). 풀이 한 번은 묶음의 크기에 비례하는데, 합은 모든 원소를 한 묶음으로 이어서 원소를 굳혀도 갈라지지 않는다
  // 마디(부분합)의 값을 뿌리부터 굳히면 "왼쪽 + 오른쪽 = 굳은 값"의 두 가지가 서로 무관해져 resplit이 묶음을 가른다. 단마다 드는 풀이가 원소 수에 비례해, 전체가 원소 수의 제곱에서 n log n이 된다
  // 마디의 값은 풀이기에 범위를 묻지 않고 셈으로 정한다: 항마다 전파만으로 본 가장 작은 값과 큰 값(Sat::probe)을 더해 마디의 구간을 얻고, 그 구간을 절로도 넣는다(늘 참이지만 풀이기는 원소까지 내려가야 안다)
  // 뿌리의 값이 굳어 있지 않거나(sum() < k), 구간의 합이 폭을 넘거나(잘려서 도는 합), 가지를 굳혀도 갈라지지 않으면(원소끼리 다른 제약으로 이어져 있다: unique, 사슬) 쓰지 않거나 거기서 그만둔다
#ifndef CONS_NODE_MIN
#define CONS_NODE_MIN 128
#endif
#ifndef CONS_PREP_MIN
#define CONS_PREP_MIN 32
#endif
  enum { NodeMin = CONS_NODE_MIN };   // 이보다 작은 묶음은 풀이가 싸서 원소를 바로 고른다(resplit의 한도와 같다). 검증용 빌드는 -DCONS_NODE_MIN=2 -DCONS_PREP_MIN=2로 작은 합도 이 길로 보낸다
  std::deque<SolveVar> nvars; std::unordered_set<int> nroots, nprep; vector<u32> nleaf;   // nprep: 준비된 합의 뿌리
  enum { PrepMin = CONS_PREP_MIN };   // 항이 이보다 적은 합은 그대로 둔다
  void prepAll() {
    nleaf.assign(rnodes.size(), 0); for (size_t i = 0; i < rnodes.size(); i++) for (int c : rnodes[i].kid) nleaf[i] += c < 0 ? 1 : nleaf[(size_t)c];   // 자식 마디가 늘 먼저 만들어진다(fold)
    for (size_t i = 0; i < rnodes.size(); i++) if (rnodes[i].up < 0 && prepTree((int)i)) nprep.insert((int)i);
    if (sat.ok && !pairOff()) bundle(); }
  vector<NIv> niv, tiv;   // niv, tiv: 마디와 항의 구간(부호 있는 값)
  NIv ivOf(int c) const { return c < 0 ? tiv[(size_t)(-1 - c)] : niv[(size_t)c]; }   // 가지 c(마디, 음수면 원소)의 구간
  struct NSt { double mu, var; u32 open; };   // 가지 아래 원소들이 저마다 구간에서 고르게 뽑힌다고 볼 때 그 합의 평균과 분산, 구간이 한 점이 아닌(아직 열린) 원소의 수
  vector<NSt> nst;
  NSt stOf(int c) const {
    if (c >= 0) return nst[(size_t)c];
    if (const NSet& s = tsets[(size_t)(-1 - c)]; !s.iv.empty()) return setStat(s);
    NIv t = tiv[(size_t)(-1 - c)]; double n = (double)(t.hi - t.lo) + 1; return {((double)t.lo + (double)t.hi) / 2, (n * n - 1) / 12, t.hi > t.lo ? 1u : 0u}; }
  // 빈 곳이 있는 값 집합(세션 35). 항의 구간 [lo, hi]만 알면 `inside {0, 1000}`의 합에서 마디 값을 없는 합(1500)으로 뽑아 고르기가 실패한다
  // 그래서 항마다 값 집합을 구간의 합집합으로 구하고(termSet), 마디마다 두 가지의 집합을 더해 나올 수 있는 합의 집합을 얻는다(sumSet). 실제 집합을 담기만 하면 된다(넓어도 틀리지 않고, 고른 값이 안 될 수 있을 뿐이다)
  // g: 집합의 값은 모두 iv[0].lo + g의 배수다(1이면 뜻이 없다). 구간이 너무 많아 합쳤을 때도 격자({0, 1000}의 합)는 남는다
  struct NSet { vector<NIv> iv; I128 g = 1; };
  vector<NSet> nset, tsets; std::unordered_set<int> nsparse;   // nset, tsets: 마디와 항의 집합(tsets가 비어 있으면 그 항은 구간 그대로다). nsparse: 빈 곳이 있는 항이 든 합의 뿌리
  enum { SetCap = 256, LeafCap = 64, GapCap = 128 };
  static bool setOff() { static const bool v = getenv("VSIM_CONS_NOSET") != nullptr; return v; }   // 검증용: 값 집합을 구하지 않는다(구간만 본다)
  static I128 gcdOf(I128 a, I128 b) { if (a < 0) a = -a; if (b < 0) b = -b; while (b) { I128 t = a % b; a = b; b = t; } return a; }
  static I128 modOf(I128 a, I128 g) { I128 r = a % g; return r < 0 ? r + g : r; }
  static NSt setStat(const NSet& s) {   // 집합에서 고르게 뽑은 값의 평균과 분산
    const double base = (double)s.iv[0].lo; double n = 0, s1 = 0, s2 = 0;
    for (NIv v : s.iv) { double len = (double)(v.hi - v.lo) + 1, mid = ((double)v.lo + (double)v.hi) / 2 - base; n += len; s1 += len * mid; s2 += len * mid * mid + len * (len * len - 1) / 12; }
    double mu = s1 / n; return {base + mu, std::max(0.0, s2 / n - mu * mu), n > 1 ? 1u : 0u}; }
  static void coarsen(vector<NIv>& v, size_t cap) {   // 구간이 cap개가 넘으면 좁은 틈부터 메운다(집합이 넓어질 뿐이다)
    if (v.size() <= cap) return;
    vector<I128> gaps; for (size_t i = 0; i + 1 < v.size(); i++) gaps.push_back(v[i + 1].lo - v[i].hi);
    size_t quota = v.size() - cap; std::nth_element(gaps.begin(), gaps.begin() + (long)(quota - 1), gaps.end()); const I128 thr = gaps[quota - 1];
    size_t less = 0; for (size_t i = 0; i < quota; i++) if (gaps[i] < thr) less++;
    size_t eq = quota - less, n = 0;
    for (size_t i = 1; i < v.size(); i++) { I128 gap = v[i].lo - v[n].hi; if (gap < thr || (gap == thr && eq > 0 && eq--)) v[n].hi = v[i].hi; else v[++n] = v[i]; }
    v.resize(n + 1); }
  static void mergeIv(vector<NIv>& v) {   // 정렬하고 겹치거나 맞닿은 구간을 합친다
    std::sort(v.begin(), v.end(), [](NIv a, NIv b) { return a.lo < b.lo; }); size_t n = 0;
    for (size_t i = 1; i < v.size(); i++) { if (v[i].lo <= v[n].hi + 1) v[n].hi = std::max(v[n].hi, v[i].hi); else v[++n] = v[i]; }
    if (!v.empty()) v.resize(n + 1); }
  static NSet sumSet(NSet a, NSet b) {   // 두 가지의 합이 가질 수 있는 값
    if (a.iv.size() * b.iv.size() > 16384) { coarsen(a.iv, 128); coarsen(b.iv, 128); }
    NSet r; r.iv.reserve(a.iv.size() * b.iv.size()); for (NIv x : a.iv) for (NIv y : b.iv) r.iv.push_back({x.lo + y.lo, x.hi + y.hi});
    mergeIv(r.iv); coarsen(r.iv, SetCap); r.g = gcdOf(a.g, b.g); return r; }   // g는 늘 1 이상이다(NSet의 기본값, termSet)
  static vector<NIv>::const_iterator ivAfter(const vector<NIv>& v, I128 x) { return std::upper_bound(v.begin(), v.end(), x, [](I128 q, NIv e) { return q < e.lo; }); }   // lo가 x보다 큰 첫 구간
  static bool inIv(const vector<NIv>& v, I128 x) { auto it = ivAfter(v, x); return it != v.begin() && x <= (it - 1)->hi; }
  static bool inSet(const NSet& s, I128 x) { return inIv(s.iv, x) && (s.g <= 1 || modOf(x - s.iv[0].lo, s.g) == 0); }
  const NSet& setOf(int c, NSet& tmp) const { if (c >= 0) return nset[(size_t)c]; const NSet& s = tsets[(size_t)(-1 - c)]; if (!s.iv.empty()) return s; tmp.iv.assign(1, tiv[(size_t)(-1 - c)]); tmp.g = 1; return tmp; }   // tmp: 집합이 없는 항(구간 하나)을 담을 자리
  // 마디 값의 후보: 그 가지의 집합 가운데 "부모 - 값"이 다른 가지의 집합에 드는 것. g1, r1, g2, r2: 값은 r1 + g1의 배수이고 r2 + g2의 배수다(1이면 보지 않는다)
  struct Cand {
    vector<NIv> iv; I128 g1 = 1, r1 = 0, g2 = 1, r2 = 0; bool easy = false;   // easy: 구간 하나에 격자만 있다(잘려 도는 합의 뿌리). 확인하는 풀이의 한도를 늘리지 않는다
    bool ok(I128 x) const { return inIv(iv, x) && (g1 <= 1 || modOf(x - r1, g1) == 0) && (g2 <= 1 || modOf(x - r2, g2) == 0); }
    I128 total() const { I128 n = 0; for (NIv v : iv) n += v.hi - v.lo + 1; return n; }
    I128 nth(I128 k) const { for (NIv v : iv) { I128 len = v.hi - v.lo + 1; if (k < len) return v.lo + k; k -= len; } return iv.back().hi; }
    // x(종 모양으로 뽑은 값)에 가까운 후보. 후보가 여러 구간이면 x가 든(없으면 가장 가까운) 구간을 고르고, 그 안에서는 가운데로 몰아 다시 뽑는다(u: [0, 1)의 난수 셋의 평균):
    // 구간 하나는 "큰 값을 가진 원소의 수"가 같은 합들이라 그 안의 값은 가운데에 몰린다. 가장 가까운 끝으로 당기면 원소가 구간의 끝 값만 갖는다. 뽑은 퍼짐 sd가 구간보다 좁으면 x 그대로다
    I128 snap(I128 x, double sd, double u) const {
      auto it = ivAfter(iv, x); bool in = it != iv.begin() && x <= (it - 1)->hi;
      if (it == iv.begin()) x = it->lo; else if (!in) x = it == iv.end() || x - (it - 1)->hi <= it->lo - x ? (it - 1)->hi : it->lo;
      if (iv.size() > 1) { it = ivAfter(iv, x) - 1; double len = (double)(it->hi - it->lo) + 1; if (!in || sd > len / 6) x = it->lo + (I128)(u * len); }
      if (g1 <= 1 && g2 <= 1) return x;
      if (g1 <= 1) { const I128 d = modOf(x - r2, g2), a = d * 2 <= g2 ? x - d : x - d + g2, b = d * 2 <= g2 ? x - d + g2 : x - d; if (ok(a)) return a; if (ok(b)) return b; }   // 격자 하나(잘려 도는 합의 뿌리): 가까운 쪽부터
      for (I128 d = 0; d <= 4096; d++) { if (ok(x - d)) return x - d; if (ok(x + d)) return x + d; }
      return x; } };
  Cand candOf(const NSet& a, const NSet& b, I128 P) const {   // a의 값 x 가운데 P - x가 b에 드는 것
    Cand c; c.g1 = a.g; c.r1 = a.iv[0].lo; c.g2 = b.g; c.r2 = P - b.iv[0].lo; size_t i = 0;
    for (size_t j = b.iv.size(); j-- > 0;) {   // P - b의 구간을 작은 것부터
      NIv y{P - b.iv[j].hi, P - b.iv[j].lo}; while (i < a.iv.size() && a.iv[i].hi < y.lo) i++;
      for (size_t k = i; k < a.iv.size() && a.iv[k].lo <= y.hi; k++) c.iv.push_back({std::max(a.iv[k].lo, y.lo), std::min(a.iv[k].hi, y.hi)}); }
    return c; }
  Cand kidCand(int k0, int k1, I128 P) const { NSet t0, t1; return k0 >= 0 ? candOf(setOf(k0, t0), setOf(k1, t1), P) : candOf(setOf(k1, t1), setOf(k0, t0), P); }   // 마디의 두 가지 k0, k1 가운데 고를 쪽(왼쪽이 마디면 왼쪽)의 후보
  // 항의 값 집합(전파만으로 본 것). 구간 안의 값 몇 개를 넣어 보아 모두 되면 빈 곳이 없다고 보고 false다(전과 같다: 값마다 넣어 보면 원소 수 × 값의 수만큼 든다)
  // 안 되는 값이 있으면 윗자리부터 비트를 정해 가며 전파가 충돌하지 않는 가지만 내려가 값을 모은다. 값이 많으면(넣어 보기 2048번) 아랫자리 cut개는 정하지 않고 그 토막을 통째로 담는다
  bool termSet(const Vec& t, NIv h, NSet& out) {
    const u32 W = (u32)t.size(); if (h.hi - h.lo < 2) return false;
    vector<int> pre; auto fitsVal = [&](I128 x) { pre.clear(); for (u32 k = 0; k < W; k++) pre.push_back((u64)x >> k & 1 ? t[k] : t[k] ^ 1); return sat.fits(pre); };
    if (fitsVal(h.lo + 1) && fitsVal(h.hi - 1) && fitsVal(h.lo + (h.hi - h.lo) / 3) && fitsVal(h.lo + (h.hi - h.lo) * 2 / 3)) return false;   // 끝 바로 안쪽과 1/3, 2/3 자리
    vector<NIv> blocks; u32 calls = 0, budget = 2048, cut = 0; bool over = false;
    auto walk = [&](auto&& self, u32 d, u64 raw) -> void {   // d: 정한 윗자리의 수, raw: 그 비트들
      if (over) return; const u32 rem = W - d;
      if (d) {
        I128 lo = sext(raw, W), hi = sext(raw | (rem ? maskW(rem) : 0), W); if (hi < h.lo || lo > h.hi) return;
        if (++calls > budget) { over = true; return; } if (!sat.tryLit(raw >> rem & 1 ? t[rem] : t[rem] ^ 1)) return;
        if (rem <= cut) { blocks.push_back({std::max(lo, h.lo), std::min(hi, h.hi)}); sat.undo(); return; } }
      const u32 i = rem - 1;
      for (u64 b = 0; b < 2; b++) self(self, d + 1, raw | b << i);
      if (d) sat.undo(); };
    walk(walk, 0, 0);
    if (over) { over = false; budget = ~0u; calls = 0; blocks.clear(); while (cut < W - 1 && ((h.hi - h.lo) >> cut) > 256) cut++; walk(walk, 0, 0); }
    mergeIv(blocks); if (blocks.empty() || (blocks.size() == 1 && blocks[0].lo <= h.lo && blocks[0].hi >= h.hi)) return false;
    coarsen(blocks, LeafCap); out.g = 0; for (NIv v : blocks) out.g = v.hi > v.lo ? 1 : gcdOf(out.g, v.lo - blocks[0].lo); if (out.g == 0) out.g = 1;
    out.iv = std::move(blocks); return true; }
  const Vec& fullOf(int c) const { return c < 0 ? rterms[(size_t)(-1 - c)] : rnodes[(size_t)c].full; }   // 가지 c의 모든 비트
  bool bigScope(Lit l) { return scopes[sat.group(l)].size() >= NodeMin; }
  Lit openLit(int c) {   // 가지 c(마디, 음수면 원소)에서 아직 정해지지 않은 리터럴 하나. 없으면 -1
    vector<int> st{c};
    while (!st.empty()) { int x = st.back(); st.pop_back(); const Vec& b = x < 0 ? rterms[(size_t)(-1 - x)] : rnodes[(size_t)x].bits; for (Lit l : b) if (l > 1 && sat.fixed(l) < 0) return l; if (x >= 0) { st.push_back(rnodes[(size_t)x].kid[1]); st.push_back(rnodes[(size_t)x].kid[0]); } }
    return -1; }
  void lateProds() {
    // 미뤄 둔 product()의 곱셈 트리(DESIGN.md "좁은 곱셈 트리"). 항과 마디를 값의 구간이 들어가는 부호 있는 폭으로 두고 곱한다: 구간이 W비트에 들어가는 동안은 잘리지 않으므로 좁은 곱셈기의 결과를
    // 부호 확장한 것이 W비트 곱과 같다. 구간이 W비트를 넘는 마디부터는 전처럼 W비트로 잘라 곱한다(2^W로 나눈 나머지는 같다). 1~4인 int끼리의 곱이 32x32가 아니라 4x4 곱셈기가 된다
    auto fit = [](Vec& v, u32 w) { Lit s = v.back(); v.resize(w, s); };   // 부호 확장하거나 자른다
    for (LateP& L : lprods) {
      const u32 W = (u32)L.root.size(); vector<NIv> iv(L.ts.size(), NIv{0, 0}); vector<char> full(L.ts.size(), 1); L.calc = true;   // full: 구간을 모른다(W비트로 잘린 값이다)
      const size_t nterm = L.ts.size(); L.nodes.reserve(nterm);
      for (size_t j = 0; j < nterm && sat.ok; j++) {
        Vec& t = L.ts[j]; const NIv v = termRange(t); const u32 w = swOf(v); if (w >= W) continue;
        iv[j] = v; full[j] = 0; t.resize(w); if (v.lo >= 0) t[w - 1] = LF; else if (v.hi < 0) t[w - 1] = LT;
        for (Lit& l : t) if (int x = l > 1 ? sat.fixed(l) : -1; x >= 0) l = x ? LT : LF; }   // 단위 절로 굳은 비트는 상수로: 곱셈기의 게이트가 접힌다
      for (char f : full) if (f) L.calc = false;
      L.iv = iv; vector<Vec> ts = L.ts; vector<int> pid(nterm, -1);   // pid: 지금 ts[i]의 마디(-1이면 아직 항 그대로)
      for (u32 lv = 1; ts.size() > 1; lv++) {
        size_t n = 0;
        for (size_t i = 0; i < ts.size(); i += 2) {
          if (i + 1 < ts.size()) {
            u32 w = W; bool f = full[i] || full[i + 1]; NIv p{0, 0};
            if (!f) { const I128 c[4] = {iv[i].lo * iv[i + 1].lo, iv[i].lo * iv[i + 1].hi, iv[i].hi * iv[i + 1].lo, iv[i].hi * iv[i + 1].hi}; p = {*std::min_element(c, c + 4), *std::max_element(c, c + 4)}; w = swOf(p); if (w >= W) { f = true; w = W; } }   // 두 폭이 모두 64 아래라 I128을 넘지 않는다
            fit(ts[i], w); fit(ts[i + 1], w); ts[i] = mulv(ts[i], ts[i + 1]); full[i] = f; iv[i] = p;
            L.nodes.push_back({ts[i], {pid[i] >= 0 ? pid[i] : -1 - (int)(i << (lv - 1)), pid[i + 1] >= 0 ? pid[i + 1] : -1 - (int)((i + 1) << (lv - 1))}, f}); pid[i] = (int)L.nodes.size() - 1; }
          if (n != i) { ts[n] = std::move(ts[i]); full[n] = full[i]; iv[n] = iv[i]; pid[n] = pid[i]; } n++; }
        ts.resize(n); }
      fit(ts[0], W); for (u32 k = 0; k < W; k++) { sat.add({L.root[k] ^ 1, ts[0][k]}); sat.add({L.root[k], ts[0][k] ^ 1}); } } }
  // 곱의 마디를 셈으로 굳힌다(DESIGN.md "곱의 마디"). 곱은 풀이기에 어렵다: 한 원소를 바꾸면 다른 원소가 그만큼을 나눠 가져야 하는데, 곱셈 회로는 그것을 전파로 알려 주지 않아 후보 값마다 한도를 넘긴다
  // 항마다 가질 수 있는 값을 전파만으로 추리고(Sat::fits), 마디마다 "두 가지의 값을 곱해 나올 수 있는 값과 그 가짓수"를 아래에서부터 구한다(잘리는 마디는 결과의 폭으로 잘린 값: 회로의 비트와 같다).
  // 그리고 뿌리부터 내려가며 마디의 값 V를 두 자식의 값 (L, R)로 가르되 가짓수의 곱에 비례하게 뽑아 단위 절로 굳힌다: 곱 제약만 보면 해마다 확률이 같다(18.5). 풀이로 확인하지 않고 전파에서 충돌하는지만 본다(fits).
  // 다른 제약 때문에 그 값으로는 풀 수 없으면 뒤의 풀이가 실패하고, solveCons가 이 방식을 끄고(prodCalc) 난수를 되돌려 다시 푼다. 값의 집합이 실제 값을 모두 담으므로, 뿌리가 가질 수 있는 값이 없으면 풀 수 없는 제약이다
  typedef vector<std::pair<long long, double>> PSet;   // (값, 그 값이 되는 원소 조합의 수. 집합마다 가장 큰 것이 1이 되게 줄여 둔다), 값의 순서로
  enum { PLeafMax = 64, PSetMax = 1 << 14, PPairMax = 1 << 23, PScanMax = 1 << 25 };   // 항의 값, 마디의 값, 집합을 만들 때 곱해 보는 쌍, 뿌리에서 훑는 쌍의 한도. 넘으면 그 곱은 전의 방식이다
  void prodFirst(LateP& L) {
    if (!L.calc || L.nodes.empty() || !sat.ok) return;
    const u32 W = (u32)L.root.size(); const size_t nt = L.ts.size(), nn = L.nodes.size(); vector<PSet> ls(nt), ns(nn); vector<int> want;
    auto eq = [&](const Vec& b, long long x) { for (size_t k = 0; k < b.size(); k++) { const bool one = (x >> k & 1) != 0; if (b[k] <= 1) { if ((b[k] == LT) != one) return false; } else want.push_back(one ? b[k] : b[k] ^ 1); } return true; };   // b == x를 want에 더한다. false: 상수 비트와 어긋난다
    for (size_t j = 0; j < nt; j++) { const NIv v = L.iv[j]; if (v.hi - v.lo >= PLeafMax) return; for (long long x = (long long)v.lo; x <= (long long)v.hi; x++) { want.clear(); if (eq(L.ts[j], x) && sat.fits(want)) ls[j].push_back({x, 1.0}); } }
    auto setOf = [&](int c) -> const PSet& { return c < 0 ? ls[(size_t)(-1 - c)] : ns[(size_t)c]; };
    auto vecOf = [&](int c) -> const Vec& { return c < 0 ? L.ts[(size_t)(-1 - c)] : L.nodes[(size_t)c].v; };
    auto mul = [&](size_t n, long long a, long long b) { const I128 x = (I128)a * b; return (long long)(L.nodes[n].full ? sext((u64)x & maskW(W), W) : x); };   // 마디 n에서 본 두 자식의 곱
    const int root = (int)nn - 1; bool rootOpen = false; long long rv = 0; { u64 raw = 0; for (u32 k = 0; k < W; k++) { const int f = sat.fixed(L.root[k]); if (f < 0) rootOpen = true; else if (f) raw |= 1ull << k; } rv = (long long)sext(raw, W); }
    size_t work = 0; std::unordered_map<long long, double> acc;
    for (size_t n = 0; n < nn; n++) {
      const PSet &A = setOf(L.nodes[n].kid[0]), &B = setOf(L.nodes[n].kid[1]);
      if ((int)n == root && !rootOpen) { if (A.size() * B.size() > PScanMax) return; break; }   // 뿌리의 값이 굳어 있으면 그 집합은 필요 없다: 내려갈 때 그 값이 되는 쌍만 훑는다
      if (n && L.nodes[n - 1].full == L.nodes[n].full && setOf(L.nodes[n - 1].kid[0]) == A && setOf(L.nodes[n - 1].kid[1]) == B) { ns[n] = ns[n - 1]; continue; }   // 같은 단의 마디는 대개 집합이 같다
      if ((work += A.size() * B.size()) > PPairMax) return;
      acc.clear(); for (auto& a : A) for (auto& b : B) acc[mul(n, a.first, b.first)] += a.second * b.second;
      if (acc.size() > PSetMax) return;
      PSet& o = ns[n]; o.assign(acc.begin(), acc.end()); std::sort(o.begin(), o.end(), [](auto& a, auto& b) { return a.first < b.first; });
      double mx = 0; for (auto& e : o) mx = std::max(mx, e.second); if (mx > 0 && std::isfinite(mx)) for (auto& e : o) e.second /= mx; }
    vector<double> w; vector<char> can;
    auto draw = [&]() -> int {   // 남은 후보 가운데 무게대로(무게를 못 쓰면 고르게) 하나. 없으면 -1
      double tot = 0; size_t n = 0; for (size_t i = 0; i < w.size(); i++) if (can[i]) { tot += w[i]; n++; } if (!n) return -1;
      const bool flat = !(tot > 0) || !std::isfinite(tot); double r = rnd01() * (flat ? (double)n : tot); int last = -1;
      for (size_t i = 0; i < w.size(); i++) if (can[i]) { last = (int)i; r -= flat ? 1 : w[i]; if (r < 0) break; } return last; };
    auto fixTo = [&] { for (int l : want) sat.add({l}); if (!want.empty()) prodUsed = true; };
    if (rootOpen) {   // 뿌리의 값부터: 전파만으로 본 범위와 굳은 비트에 맞는 값 가운데서 가짓수대로
      const PSet& R = ns[(size_t)root]; const NIv pr = termRange(L.root); bool got = false, any = false; w.assign(R.size(), 0); can.assign(R.size(), 0);
      for (size_t i = 0; i < R.size(); i++) {
        const long long x = R[i].first, t = (long long)sext((u64)x & maskW(W), W); bool ok = t >= pr.lo && t <= pr.hi;
        for (u32 k = 0; k < W && ok; k++) if (int f = sat.fixed(L.root[k]); f >= 0 && (f != 0) != ((x >> k & 1) != 0)) ok = false;
        if (ok) { can[i] = 1; w[i] = R[i].second; any = true; } }
      if (!any) { sat.add({LF}); return; }   // 뿌리가 가질 수 있는 값이 없다: 풀 수 없다
      for (int t = 0; t < 16 && !got; t++) { const int i = draw(); if (i < 0) break; want.clear(); rv = R[(size_t)i].first; if (eq(L.root, rv) && eq(L.nodes[(size_t)root].v, rv) && sat.fits(want)) { fixTo(); got = true; } else can[(size_t)i] = 0; }
      if (!got) return; }
    vector<std::pair<int, long long>> st{{root, rv}};
    while (!st.empty() && sat.ok) {
      const auto [n, V] = st.back(); st.pop_back(); const int k0 = L.nodes[(size_t)n].kid[0], k1 = L.nodes[(size_t)n].kid[1]; const PSet &A = setOf(k0), &B = setOf(k1); const bool full = L.nodes[(size_t)n].full;
      auto find = [&](long long x) -> const std::pair<long long, double>* { auto it = std::lower_bound(B.begin(), B.end(), x, [](auto& e, long long y) { return e.first < y; }); return it != B.end() && it->first == x ? &*it : nullptr; };
      auto match = [&](long long l, auto&& fn) {   // l과 곱해 V가 되는 오른쪽 값마다 fn. 잘리지 않는 마디는 나눗셈으로 바로 찾고(0 곱하기 무엇이든은 전부), 잘리는 마디는 훑는다
        if (full || l == 0) { for (auto& e : B) if (mul((size_t)n, l, e.first) == V) fn(e); }
        else if (V % l == 0) if (auto* e = find(V / l)) fn(*e); };
      w.assign(A.size(), 0); can.assign(A.size(), 0); bool any = false;
      for (size_t i = 0; i < A.size(); i++) match(A[i].first, [&](auto& e) { can[i] = 1; w[i] += A[i].second * e.second; any = true; });
      if (!any) { if (n == root && !rootOpen) sat.add({LF}); continue; }   // 굳어 있던 뿌리의 값을 만드는 쌍이 없다: 풀 수 없다
      for (int t = 0; t < 8; t++) {
        const int i = draw(); if (i < 0) break; const long long l = A[(size_t)i].first; long long r = 0; double tot = 0, x;
        match(l, [&](auto& e) { tot += e.second; r = e.first; }); x = rnd01() * tot; bool done = false;
        match(l, [&](auto& e) { if (!done && (x -= e.second) < 0) { r = e.first; done = true; } });   // 오른쪽 값이 여럿이면 제 가짓수대로
        want.clear(); if (eq(vecOf(k0), l) && eq(vecOf(k1), r) && sat.fits(want)) { fixTo(); if (k0 >= 0) st.push_back({k0, l}); if (k1 >= 0) st.push_back({k1, r}); break; }
        can[(size_t)i] = 0; } } }
  NIv termRange(const Vec& t) {   // 전파만으로 본 항의 범위(부호 있는 값). 실제 범위를 담는다
    const u32 W = (u32)t.size(); NIv r{0, 0}; r.lo = sext(probeEnd(t, true, false), W); r.hi = sext(probeEnd(t, true, true), W); return r; }
  void leConst(const Vec& x, u64 u) {   // 부호 없는 x <= u를 절로: u의 비트가 0인 자리마다 "그 위가 u 이상이면 이 비트는 0"
    vector<int> cl; u32 W = (u32)x.size();
    for (u32 k = 0; k < W; k++) if (!(u >> k & 1) && x[k] != LF) { cl.assign(1, x[k] ^ 1); for (u32 q = k + 1; q < W; q++) if (u >> q & 1) cl.push_back(x[q] ^ 1); sat.addClause(cl); } }
  void within(Vec x, NIv iv) {   // 부호 있는 lo <= x <= hi
    u32 W = (u32)x.size(); u64 m = maskW(W), top = 1ull << (W - 1); x.back() ^= 1;
    leConst(x, ((u64)iv.hi ^ top) & m); for (Lit& l : x) l ^= 1; leConst(x, ~((u64)iv.lo ^ top) & m); }
  void notIn(Vec x, I128 g1, I128 g2) {   // 부호 있는 x는 [g1, g2]에 없다(새 변수 없이): 그 구간을 윗자리가 같은 토막들로 나누고, 토막마다 "윗자리 가운데 하나는 다르다"를 절로 넣는다
    const u32 W = (u32)x.size(); const u64 m = maskW(W), top = 1ull << (W - 1); x.back() ^= 1; u64 u = ((u64)g1 ^ top) & m; const u64 e = ((u64)g2 ^ top) & m; vector<int> cl;
    for (;;) {
      u32 lg = 0; while (lg < W && !(u >> lg & 1) && (lg < 63 ? u + ((2ull << lg) - 1) <= e : u == 0 && e == ~0ull)) lg++;   // u에서 시작해 e를 넘지 않는 가장 큰 토막(2^lg개)
      cl.clear(); for (u32 k = lg; k < W; k++) cl.push_back(u >> k & 1 ? x[k] ^ 1 : x[k]); sat.addClause(cl);
      const u64 last = lg >= 64 ? e : u + ((1ull << lg) - 1); if (last >= e) break; u = last + 1; } }
  int rootOf(int n) const { while (rnodes[(size_t)n].up >= 0) n = rnodes[(size_t)n].up; return n; }
  I128 nodeVal(int n) { const Vec& b = rnodes[(size_t)n].full; u64 raw = 0; for (size_t k = 0; k < b.size(); k++) if (sat.fixed(b[k]) == 1) raw |= 1ull << k; return sext(raw, (u32)b.size()); }
  bool anyOpen(const Vec& b) const { for (Lit l : b) if (sat.fixed(l) < 0) return true; return false; }   // 아직 정해지지 않은 비트가 있다
  bool oneGroup(const Vec& b) { int key = -1; for (Lit l : b) if (sat.fixed(l) < 0) { int g = sat.group(l); if (key < 0) key = g; else if (g != key) return false; } return true; }
  // 마디 n의 값을 [A, B]에서 고른다. 뽑는 방법은 셋이다(A == B면 어느 것이든 그 값이고, Bell은 이때 난수를 쓰지 않는다)
  // Bell: 값을 열린 원소들이 고르게 나눠 가진 것처럼 평균 mu 둘레에 표준편차 sd로 몰아 뽑는다. 구간에서 고르게 뽑으면 단마다 한쪽으로 쏠려 원소가 양 끝의 값만 갖는다
  //   퍼짐은 열린 원소만으로 센다: 굳은 원소까지 세면 남은 몇 원소가 가질 수 있는 조합의 끝 쪽이 나오지 않는다
  // Flat: 고르게 뽑는다(두 가지에 열린 원소가 하나씩일 때: 조합마다 확률이 같다)
  // Tail: 뿌리를 고를 때 평균이 구간 밖에 있으면, 평균에 가까운 끝에서 지수 분포(자리마다 e^-lam배)로 떨어진 값을 뽑는다
  // false: 고르지 못했다(다른 제약 때문에 뽑은 값들이 안 되거나 어렵다). 그 아래는 전처럼 원소를 바로 고른다
  // Trunc: 종 모양을 구간으로 자른 것 그대로(구간이 퍼짐보다 좁을 때: 잘려 도는 합에서 넘친 횟수를 고른 뒤의 아랫자리). 고르게 뽑아 밀도의 비로 받아들인다
  enum Draw { Bell, Flat, Tail, Trunc };
  bool nodePick(int n, I128 A, I128 B, Draw how = Bell, double mu = 0, double sd = 0, double lam = 0, const Cand* cd = nullptr) { return pickBits(rnodes[(size_t)n].full, A, B, how, mu, sd, lam, cd); }
  bool pickBits(const Vec& b, I128 A, I128 B, Draw how, double mu, double sd, double lam, const Cand* cd = nullptr) {   // b: 마디의 비트(잘려 도는 합의 뿌리는 그 윗자리만)
    u32 W = (u32)b.size(); int f = -1; for (u32 i = 0; i < W && f < 0; i++) if (sat.fixed(b[i]) < 0) f = (int)i;
    if (f < 0) return true;
    if (cd) { if (cd->iv.empty()) return false; A = std::max(A, cd->iv.front().lo); B = std::min(B, cd->iv.back().hi); }   // 빈 곳이 있는 집합: 후보 안에서만 고른다
    if (A > B || !oneGroup(b)) return false;
    nvars.emplace_back(); SolveVar& v = nvars.back(); v.w = W; v.ty = tyBit; v.bits = b;
    int key = sat.group(b[(size_t)f]); vector<int>& scope = scopes[key]; prune(scope);
    members[key].push_back(&v); whole.erase(key); hard = false; stop = sat.conflicts + ((cd && !cd->easy) || joint ? 2000 : 200); bool ok = false; u64 span = (u64)(B - A); auto flatOff = [&] { return std::min<u64>(span, (u64)(rnd01() * ((double)span + 1))); };
    for (int t = 0; t < 4 && !hard && !ok; t++) {
      u64 off = 0;
      if (how == Flat) off = flatOff();
      else if (how == Trunc) { const double m = mu - (double)A, dc = std::min(std::max(m, 0.0), (double)span) - m; for (int r = 0; r < 64; r++) { off = flatOff(); const double dx = (double)off - m; if (rnd01() < std::exp(-(dx * dx - dc * dc) / (2 * sd * sd))) break; } }
      else if (how == Tail) { double e = std::floor(-std::log(1 - rnd01()) / lam); u64 d = e >= (double)span ? span : (u64)e; off = mu < (double)A ? d : span - d; }
      else if (span) {
        double c = std::min(std::max(mu - (double)A, 0.0), (double)span), x = 0;   // 평균이 구간 밖이면 가까운 끝에서 퍼뜨린다. 구간을 벗어난 값은 다시 뽑고, 여덟 번 다 벗어나면 끝으로 당긴다
        for (int r = 0; r < 8; r++) { double g = -6; for (int i = 0; i < 12; i++) g += rnd01(); x = std::floor(c + g * sd + 0.5); if (x >= 0 && x <= (double)span) break; }
        off = x <= 0 ? 0 : std::min<u64>(span, (u64)x); }
      I128 pickv = A + (I128)off;
      if (cd) { if (how == Flat) pickv = cd->nth((I128)(rnd01() * (double)cd->total())); else pickv = cd->snap(pickv, sd, (rnd01() + rnd01() + rnd01()) / 3); if (pickv < A || pickv > B || !cd->ok(pickv)) continue; }
      Value c = Value::mkInt(W, (u64)pickv & maskW(W)); if (tryVal(v, c, scope, true) == 1) { fix(v, c); ok = true; }
      if (!span) break; }
    if (ok) resplit(key); return ok; }
  // 합 하나를 준비한다(sample이 묶음을 만들기 전에 부른다): 항과 마디의 구간을 구해 절로 넣는다. false면 이 합에는 쓰지 않는다
  bool prepTree(int root) {
    u32 W = (u32)rnodes[(size_t)root].full.size(); if (W < 2 || W > 64 || !sat.ok) return false;
    const bool rootOpen = anyOpen(rnodes[(size_t)root].full);   // 뿌리의 값이 정해지지 않은 합(sum() < k, sum() == 난수 변수)은 rootFirst가 뿌리부터 고른다
    if (nleaf[(size_t)root] < PrepMin) return false;
    niv.resize(rnodes.size()); nst.resize(rnodes.size()); tiv.resize(rterms.size()); nset.resize(rnodes.size()); tsets.resize(rterms.size());
    vector<int> ord, st{root}; bool sparse = false;
    while (!st.empty()) {
      int n = st.back(); st.pop_back(); ord.push_back(n); if (rnodes[(size_t)n].full.size() != W) return false;
      for (int c : rnodes[(size_t)n].kid) { if (c >= 0) { st.push_back(c); continue; } const Vec& t = rterms[(size_t)(-1 - c)]; if (t.size() != W) return false; NIv h = termRange(t); tiv[(size_t)(-1 - c)] = h; if (!setOff() && termSet(t, h, tsets[(size_t)(-1 - c)])) sparse = true; } }
    const I128 mn = -((I128)1 << (W - 1)), mx = ((I128)1 << (W - 1)) - 1;
    for (size_t i = ord.size(); i-- > 0;) {   // 자식부터: 마디의 구간과 합의 통계. 폭을 넘으면 합이 잘려서 돈다: 구간으로 셈할 수 없다
      const size_t n = (size_t)ord[i]; const RNode& N = rnodes[n]; NIv a = ivOf(N.kid[0]), b = ivOf(N.kid[1]); NIv r{a.lo + b.lo, a.hi + b.hi}; if (r.lo < mn || r.hi > mx) return false; niv[n] = r;
      NSt sa = stOf(N.kid[0]), sb = stOf(N.kid[1]); nst[n] = {sa.mu + sb.mu, sa.var + sb.var, sa.open + sb.open};
      if (sparse) { NSet t0, t1; nset[n] = sumSet(setOf(N.kid[0], t0), setOf(N.kid[1], t1)); } }
    if (sparse) {
      nsparse.insert(root);
      if (!rootOpen && !inSet(nset[(size_t)root], nodeVal(root))) { sat.add({LF}); return false; } }   // 합이 나올 수 없는 값으로 굳어 있다: 풀 수 없다
    for (int n : ord) {
      const RNode& N = rnodes[(size_t)n]; if (n != root || rootOpen) within(N.full, niv[(size_t)n]);
      if (sparse && (n != root || rootOpen)) if (const vector<NIv>& iv = nset[(size_t)n].iv; iv.size() <= GapCap + 1) for (size_t i = 0; i + 1 < iv.size(); i++) notIn(N.full, iv[i].hi + 1, iv[i + 1].lo - 1);   // 마디의 값은 빈 곳에 없다
      if (N.full.back() > 1) sat.top(N.full.back()); for (int c : N.kid) if (c < 0) { const Vec& t = fullOf(c); within(t, ivOf(c)); if (t.back() > 1) sat.top(t.back()); } }
    // 자식은 부모보다 클 수 없다(둘 다 가장 작은 값에서 잰 크기로). 덧셈 회로의 전파만으로는 윗자리를 정할 때 이것이 보이지 않아, 자식에 너무 큰 값을 준 결정이 아랫자리까지 다 정한 뒤에야 충돌한다
    // 자리마다 덧셈에서 따라 나오는 절 넷을 더한다(새 변수 없음): 나가는 올림이 없고 합의 비트가 0이면 두 항의 비트와 들어오는 올림도 0이다. 윗자리부터 값을 정해 내려갈 때 전파가 끊기지 않는다
    // 오른쪽 가지의 가장 작은 값 lo가 0이 아니면 "왼쪽 <= 부모 - lo"를 견주는 회로를 따로 둔다(위의 절은 lo가 0일 때의 것이다). 상수는 부모 쪽에 더한다: 부모가 먼저 정해지므로 전파만으로 한계가 나온다
    for (int n : ord) {
      const RNode& N = rnodes[(size_t)n]; if (N.cin.empty()) continue;
      const Vec &x0 = fullOf(N.kid[0]), &x1 = fullOf(N.kid[1]);
      for (u32 k = 0; k + 1 < N.cin.size(); k++) { Lit p = N.full[k], ci = N.cin[k], co = N.cin[k + 1]; for (Lit c : {x0[k], x1[k]}) { sat.add({c ^ 1, p, co}); sat.add({c, p, ci ^ 1, co}); } }
      I128 lo1 = ivOf(N.kid[1]).lo;
      if (lo1 == 0 || niv[(size_t)n].hi - lo1 > mx || niv[(size_t)n].lo - lo1 < mn) continue;
      // 두 값(왼쪽, 부모 - lo)은 모두 [왼쪽의 lo, 부모의 hi - lo]에 있다. 그 구간이 들어가는 가장 좁은 부호 있는 폭의 아랫자리만 견주고(윗자리는 부호의 반복이다), 이미 굳은 비트는 상수로 접는다: 회로가 값의 범위만큼만 커진다
      leOff(x0, N.full, -lo1, ivOf(N.kid[0]).lo, niv[(size_t)n].hi - lo1); }   // 왼쪽 <= 부모 - lo. 구간은 위에서 본 대로 폭 W에 든다
    return sat.ok; }
  // 뿌리의 값이 열려 있는 준비된 합: 원소를 고르기 전에 뿌리의 값(합)부터 고른다. 그러면 뿌리가 굳은 합과 같아져 nodeFirst가 마디를 굳혀 내려간다
  // 합의 값은 원소가 저마다 구간에서 고르게 나올 때의 분포(평균 mu, 분산 var의 종 모양)를 따라 뽑는다: 해마다 확률이 같으면 합은 해가 많은 값에 몰린다(18.5)
  // 다른 제약이 허락하는 구간 [A, B](전파만으로 본 것)가 평균을 담지 않으면 해의 수는 평균에 가까운 끝에서 멀어질수록 급히 줄어든다. 줄어드는 비율은 종 모양의 꼬리(d/var), 그 반쪽의 폭(1/sd),
  // 합이 구간의 끝에 가까울 때의 비율(여유 s를 열린 원소 k개가 나눠 갖는 가짓수는 s가 하나 줄 때 s/(s+k)배) 가운데 가장 급한 것을 쓴다
  void rootFirst(int root, bool win = false) {   // win: 잘려 도는 합의 윗자리를 고른 뒤 그 창 안에서 다시 고르는 중이다
    const Vec& b = rnodes[(size_t)root].full; if (!anyOpen(b)) return;
    Lit l0 = openLit(root); if (l0 < 0 || !bigScope(l0)) return;
    NIv r = termRange(b), s = niv[(size_t)root]; I128 A = std::max(r.lo, s.lo), B = std::min(r.hi, s.hi); NSt t = nst[(size_t)root];
    if (auto it = bunOf.find(root); it != bunOf.end()) {   // 묶인 다른 합의 값이 굳어 있으면 그 값 + 차의 구간 안에서 고른다
      const Bun& U = buns[(size_t)it->second.first]; const size_t k = U.roots.size(), i = (size_t)it->second.second;
      for (size_t j = 0; j < k; j++) if (j != i && !anyOpen(rnodes[(size_t)U.roots[j]].full)) { const DSt& D = U.d[i * k + j].back(); I128 v = nodeVal(U.roots[j]); A = std::max(A, v + D.lo); B = std::min(B, v + D.hi); } }
    double sd = std::sqrt(t.var), lam = 0;
    if (t.var > 0 && (t.mu < (double)A || t.mu > (double)B)) {
      bool below = t.mu > (double)B; double d = below ? t.mu - (double)B : (double)A - t.mu, edge = below ? (double)(B - s.lo) : (double)(s.hi - A);
      lam = std::max(d / t.var, 1 / sd); if (edge > 0) lam = std::max(lam, std::log1p((double)t.open / edge)); else lam = 1e9; }
    Cand cd; bool flat = false, sp = nsparse.count(root) != 0; if (sp) { const NSet& S = nset[(size_t)root]; cd.iv = S.iv; cd.g1 = S.g; cd.r1 = S.iv[0].lo; }
    // 잘려 도는 합(넓게 만든 트리): 뿌리의 아랫자리 Wp개가 결과다. 결과가 굳어 있으면 뿌리는 "그 값 + 2^Wp의 배수" 가운데서 고른다.
    // 열려 있으면 윗자리(넘친 횟수)를 먼저 종 모양으로 고르고, 그 창 안에서 아랫자리를 다시 고른다(이때는 잘리지 않는 합과 같다)
    if (auto w = nwrap.find(root); w != nwrap.end()) {
      const u32 Wp = w->second; const Vec lowv(b.begin(), b.begin() + Wp);
      if (!anyOpen(lowv)) { cd.g2 = (I128)1 << Wp; cd.r2 = nodeVal(root) & (cd.g2 - 1); if (!sp) { cd.iv.assign(1, NIv{A, B}); cd.easy = true; } sp = true; }
      else if (win && !sp && !setOff()) {   // 창 안에서: 결과에 빈 곳이 있으면(`sum() inside {7, [250:252]}`) 전파로 본 값 집합 가운데서 고른다
        NSet ls; if (termSet(lowv, termRange(lowv), ls)) {
          const I128 base = nodeVal(root) & ~(((I128)1 << Wp) - 1), m = (I128)1 << Wp;
          for (NIv v : ls.iv) { if (v.lo < 0 && v.hi >= 0) { cd.iv.push_back({base + v.lo + m, base + m - 1}); v.lo = 0; } const I128 o = v.lo < 0 ? m : 0; cd.iv.push_back({base + v.lo + o, base + v.hi + o}); }
          mergeIv(cd.iv); sp = true; flat = true; } }
      else if (const Vec hiv(b.begin() + Wp, b.end()); anyOpen(hiv)) { const double sc = std::ldexp(1.0, -(int)Wp); if (pickBits(hiv, A >> Wp, B >> Wp, lam > 0 ? Tail : Bell, t.mu * sc - 0.5, sd * sc, lam / sc)) rootFirst(root, true); return; } }
    nodePick(root, A, B, win && sd * 4 > (double)(B - A) ? (flat ? Flat : Trunc) : lam > 0 ? Tail : Bell, t.mu, sd, lam, sp ? &cd : nullptr); }
  // 자리가 맞는 합의 묶음(세션 36): 한 배열에 합이 둘 걸리면(앞 절반의 합과 전체의 합) 두 트리가 원소를 함께 써서, 한 트리의 마디만 굳혀서는 묶음이 갈라지지 않고
  // 뽑은 값이 다른 트리 때문에 안 되는 것도 전파로 보이지 않는다. 항의 수가 같고 자리마다 항이 같거나 한쪽이 상수인 트리들은 모양이 같으므로(fold가 같은 순서로 묶는다)
  // 같은 자리의 마디끼리 "X - Y는 한쪽에만 있는 항들의 합"이다. 그 차의 구간과 통계(DSt)를 구해 두고, 트리들을 함께 내려가며 자리마다 모든 트리의 마디를 굳힌다(nodeFirstMany)
  struct DSt { I128 lo = 0, hi = 0; double mu = 0, var = 0; void add(const DSt& q) { lo += q.lo; hi += q.hi; mu += q.mu; var += q.var; } };
  struct Bun { vector<int> roots; int cnt = 0; vector<vector<DSt>> d; vector<vector<char>> cst; };   // d[i * k + j][자리]: (i째 트리의 마디) - (j째 트리의 마디). 자리는 뿌리에서 잰 거리(뿌리가 cnt - 1). cst[i][자리]: 그 마디가 처음부터 상수다(알려 주는 것이 없다)
  vector<Bun> buns; std::unordered_map<int, std::pair<int, int>> bunOf;   // 뿌리 -> (묶음, 그 안의 순서)
  enum { BunMax = 4 };
  static bool pairOff() { static const bool v = getenv("VSIM_CONS_NOPAIR") != nullptr; return v; }   // 검증용: 트리를 묶지 않는다(전의 방식)
  DSt leafD(int ca, int cb) const {   // 같은 자리의 두 항 a, b의 차 a - b(같은 항이면 0, 아니면 한쪽이 상수다)
    if (fullOf(ca) == fullOf(cb)) return {};
    NIv ia = ivOf(ca), ib = ivOf(cb); NSt sa = stOf(ca), sb = stOf(cb); return {ia.lo - ib.hi, ia.hi - ib.lo, sa.mu - sb.mu, sa.var + sb.var}; }
  int treeSize(int root) const {   // 트리의 마디가 rnodes에 이어서 놓여 있으면 그 수, 아니면 0
    int n = 0, lo = root; vector<int> st{root};
    while (!st.empty()) { int x = st.back(); st.pop_back(); n++; lo = std::min(lo, x); for (int c : rnodes[(size_t)x].kid) if (c >= 0) st.push_back(c); }
    return root - lo + 1 == n ? n : 0; }
  // 두 트리의 자리가 맞는가(0: 아니다, 1: 맞지만 함께 쓰는 항이 없다, 2: 함께 쓰는 항이 있다). 맞으면 d에 자리마다 a - b의 구간과 통계를 적는다
  int aligned(int ra, int rb, int cnt, vector<DSt>& d) {
    if (rnodes[(size_t)ra].full.size() != rnodes[(size_t)rb].full.size()) return 0;
    const int ba = ra - cnt + 1, bb = rb - cnt + 1; bool shared = false; d.assign((size_t)cnt, DSt());
    for (int r = 0; r < cnt; r++) for (int k = 0; k < 2; k++) {
      const int ca = rnodes[(size_t)(ba + r)].kid[k], cb = rnodes[(size_t)(bb + r)].kid[k]; DSt& o = d[(size_t)r];
      if ((ca < 0) != (cb < 0)) return 0;
      if (ca >= 0) { if (ca - ba != cb - bb) return 0; o.add(d[(size_t)(ca - ba)]); continue; }
      const Vec &ta = fullOf(ca), &tb = fullOf(cb); const bool ka = !anyOpen(ta), kb = !anyOpen(tb);
      if (ta == tb) { if (!ka) shared = true; continue; }
      if (!ka && !kb) return 0;
      o.add(leafD(ca, cb)); }
    return shared ? 2 : 1; }
  // x <= y + c를 견주는 회로(두 쪽의 값이 모두 [lo, hi]에 있다). 그 구간이 들어가는 가장 좁은 부호 있는 폭의 아랫자리만 견주고(윗자리는 부호의 반복이다), 이미 굳은 비트는 상수로 접는다: 회로가 값의 범위만큼만 커진다
  // 폭에 들지 않으면 넣지 않는다. prepTree의 "왼쪽 <= 부모 - lo"와 bundle의 "X <= Y + 차"가 쓴다
  void leOff(const Vec& xf, const Vec& yf, I128 c, I128 lo, I128 hi) {
    const u32 Wm = swOf({lo, hi}); if (Wm > xf.size()) return;
    auto low = [&](const Vec& v) { Vec r(v.begin(), v.begin() + Wm); for (Lit& l : r) if (int f = sat.fixed(l); f >= 0) l = f ? LT : LF; return r; };
    Vec d = low(yf), x = low(xf); Lit cy = LF, lt = LF;   // d = y + c(상수를 더한다), lt = d < x. 올림과 견주기는 자리마다 다수결 게이트 하나다
    for (u32 k = 0; k < Wm; k++) { Lit pk = d[k], ck = (u64)c >> k & 1 ? LT : LF; d[k] = Xor(Xor(pk, ck), cy); cy = Maj(pk, ck, cy); Lit a = d[k], b = x[k]; if (k + 1 == Wm) std::swap(a, b); lt = Maj(a ^ 1, b, lt); }
    sat.add({lt ^ 1}); }
  void bundle() {   // 준비된 합 가운데 자리가 맞고 항을 함께 쓰는 것끼리 묶는다
    vector<int> rs(nprep.begin(), nprep.end()); std::sort(rs.begin(), rs.end()); if (rs.size() < 2) return;
    vector<DSt> d;
    for (int r : rs) {
      const int cnt = treeSize(r); if (!cnt) continue; bool put = false;
      for (size_t b = 0; b < buns.size() && !put; b++) {
        Bun& B = buns[b]; if (B.cnt != cnt || B.roots.size() >= BunMax) continue;
        bool all = true, share = false; for (int q : B.roots) { int a = aligned(r, q, cnt, d); if (!a) { all = false; break; } share = share || a == 2; }
        if (all && share) { B.roots.push_back(r); put = true; } }
      if (!put) { buns.emplace_back(); buns.back().roots.push_back(r); buns.back().cnt = cnt; } }
    for (size_t b = 0; b < buns.size(); b++) {
      Bun& B = buns[b]; const size_t k = B.roots.size(); if (k < 2) continue;
      B.d.resize(k * k); B.cst.resize(k); for (size_t i = 0; i < k; i++) { bunOf[B.roots[i]] = {(int)b, (int)i}; B.cst[i].resize((size_t)B.cnt); for (int r = 0; r < B.cnt; r++) B.cst[i][(size_t)r] = !anyOpen(rnodes[(size_t)(B.roots[i] - B.cnt + 1 + r)].full); for (size_t j = 0; j < k; j++) if (i != j) aligned(B.roots[i], B.roots[j], B.cnt, B.d[i * k + j]); }
      // 같은 자리의 두 마디 X, Y가 서로 다른 값이면 "Y + 차의 최소 <= X <= Y + 차의 최대"를 견주는 회로를 넣는다(늘 참이다). 이것이 없으면 한 트리의 마디를 큰 값 쪽으로 결정한 것이 다른 트리의 합과 어긋나는 것을 원소까지 내려가서야 안다
      for (size_t i = 0; i < k; i++) for (size_t j = i + 1; j < k; j++) for (int r = 0; r < B.cnt; r++) {
        const int x = B.roots[i] - B.cnt + 1 + r, y = B.roots[j] - B.cnt + 1 + r; const Vec &fx = rnodes[(size_t)x].full, &fy = rnodes[(size_t)y].full; if (fx == fy || !anyOpen(fx) || !anyOpen(fy)) continue;
        const DSt& D = B.d[i * k + j][(size_t)r]; const NIv a = niv[(size_t)x], b = niv[(size_t)y];
        if (D.hi < a.hi - b.lo) leOff(fx, fy, D.hi, std::min(a.lo, b.lo + D.hi), std::max(a.hi, b.hi + D.hi));   // X <= Y + D.hi (구간만으로 이미 참이면 넣지 않는다)
        if (D.lo > a.lo - b.hi) leOff(fy, fx, -D.lo, std::min(b.lo, a.lo - D.lo), std::max(b.hi, a.hi - D.lo)); } } }
  // 묶인 트리들을 함께 내려간다. 자리마다 트리를 차례로 돌며 그 마디의 자식을 고르는데, 구간은 자기 트리의 것과 "다른 트리의 같은 자리 마디가 가질 수 있는 구간 + 차의 구간"의 교집합이고,
  // 평균과 퍼짐은 그 종 모양들의 곱이다(정밀도 1/분산으로 잰 가중 평균). 다른 트리의 마디가 이미 굳었으면 그 값 + 차가 된다. 자리의 마디가 모두 굳으면 두 가지가 갈라진다
  bool joint = false;   // 묶인 트리를 함께 내려가는 중이다. 한 트리의 마디 값을 확인하는 풀이가 다른 트리의 값도 함께 옮겨야 해서 conflict 한도를 넉넉히 준다
  void nodeFirstMany(const Bun& B) {
    const size_t k = B.roots.size(); vector<int> base(k); vector<char> act(k, 0); bool any = false;
    for (size_t i = 0; i < k; i++) {
      const int r = B.roots[i]; base[i] = r - B.cnt + 1; nroots.insert(r);
      if (anyOpen(rnodes[(size_t)r].full)) continue;   // 뿌리를 고르지 못한 합은 빼고 한다
      Lit l0 = openLit(r); if (l0 >= 0 && bigScope(l0)) act[i] = 1, any = true; }
    if (!any) return;
    vector<int> st{B.cnt - 1}; int stuck = 0; vector<Cand> cds(k); vector<char> ok(k); joint = true; struct Off { bool& f; ~Off() { f = false; } } off{joint};
    while (!st.empty()) {
      const int rel = st.back(); st.pop_back(); const RNode& N0 = rnodes[(size_t)(base[0] + rel)]; if (N0.kid[0] < 0 && N0.kid[1] < 0) continue;
      const int t = N0.kid[0] >= 0 ? 0 : 1, krel = N0.kid[t] - base[0];   // 고를 자식(모양이 같으므로 어느 트리에서나 같다)
      bool conn = false, go[2] = {false, false};
      for (size_t i = 0; i < k; i++) {
        ok[i] = 0; const int n = base[i] + rel; if (!act[i] || anyOpen(rnodes[(size_t)n].full)) continue;
        const int k0 = rnodes[(size_t)n].kid[0], k1 = rnodes[(size_t)n].kid[1]; Ctx c = ctxOf(n);
        double prec = c.sd > 0 ? 1 / (c.sd * c.sd) : 0, ms = c.m * prec; bool flat = c.how == Flat;
        for (size_t j = 0; j < k; j++) {
          if (j == i || B.cst[j][(size_t)krel]) continue; const int nj = base[j] + rel, kj = base[j] + krel; DSt D = B.d[i * k + j][(size_t)krel];
          if (rnodes[(size_t)nj].full == rnodes[(size_t)n].full && rnodes[(size_t)kj].full == rnodes[(size_t)(base[i] + krel)].full) continue;   // 부모도 자식도 같은 마디다(두 트리가 이 가지를 함께 쓴다): 같은 것을 두 번 세지 않는다
          if (!anyOpen(rnodes[(size_t)nj].full)) {   // 두 부모가 다 굳었다: 형제 쪽의 차도 정해진 범위에 있어야 하므로 이 자식의 차가 더 좁아진다. 평균과 분산은 두 차의 합이 굳었을 때의 것
            const int si = rnodes[(size_t)n].kid[1 - t], sj = rnodes[(size_t)nj].kid[1 - t]; const DSt S = si >= 0 ? B.d[i * k + j][(size_t)(si - base[i])] : leafD(si, sj);
            const I128 pd = c.P - nodeVal(nj); const double vs = D.var + S.var;
            D.mu += vs > 0 ? ((double)pd - D.mu - S.mu) * D.var / vs : 0; D.var = vs > 0 ? D.var * S.var / vs : 0; D.lo = std::max(D.lo, pd - S.hi); D.hi = std::min(D.hi, pd - S.lo); }
          I128 a, b; double m, sd; bool qflat = false;
          if (!anyOpen(rnodes[(size_t)kj].full)) { a = b = nodeVal(kj); m = (double)a; sd = 0; }
          else if (!anyOpen(rnodes[(size_t)nj].full)) { Ctx q = ctxOf(nj); a = q.A; b = q.B; m = q.m; sd = q.sd; qflat = q.how == Flat; }
          else continue;
          c.A = std::max(c.A, a + D.lo); c.B = std::min(c.B, b + D.hi);
          const double s2 = sd * sd + D.var; if (s2 > 0) { ms += (m + D.mu) / s2; prec += 1 / s2; if (!qflat || D.var > 0) flat = false; } }   // 저쪽도 열린 원소가 하나씩이고 차가 상수면 여전히 조합마다 확률이 같다
        if (prec > 0) { c.m = ms / prec; c.sd = std::sqrt(1 / prec); }
        const bool sp = nsparse.count(B.roots[i]) != 0; if (sp) cds[i] = kidCand(k0, k1, c.P);
        if (!nodePick(k0 >= 0 ? k0 : k1, c.A, c.B, flat ? Flat : Bell, c.m, c.sd, 0, sp ? &cds[i] : nullptr)) continue;
        if (k0 >= 0 && k1 >= 0) { I128 v = c.P - nodeVal(k0); if (!nodePick(k1, v, v)) continue; }
        ok[i] = 1; }
      for (size_t i = 0; i < k; i++) if (ok[i]) {
        const RNode& N = rnodes[(size_t)(base[i] + rel)]; Lit x = openLit(N.kid[0]), y = openLit(N.kid[1]);
        if (x >= 0 && y >= 0 && sat.group(x) == sat.group(y)) conn = true;
        if (N.kid[0] >= 0 && x >= 0 && bigScope(x)) go[0] = true;
        if (N.kid[1] >= 0 && y >= 0 && bigScope(y)) go[1] = true; }
      if (conn && ++stuck > 2) return;   // 갈라지지 않았다(nodeFirst와 같다)
      if (go[1]) st.push_back(N0.kid[1] - base[0]);
      if (go[0]) st.push_back(N0.kid[0] - base[0]); } }
  // 값이 P로 굳은 마디 n의 자식 하나(왼쪽이 마디면 왼쪽, 원소면 오른쪽)를 고를 구간 [A, B]와 뽑는 방법
  struct Ctx { I128 P, A, B; double m, sd; Draw how; };
  Ctx ctxOf(int n) {
    const int k0 = rnodes[(size_t)n].kid[0], k1 = rnodes[(size_t)n].kid[1];
    I128 P = nodeVal(n); NIv a = ivOf(k0), b = ivOf(k1); NSt sa = stOf(k0), sb = stOf(k1);
    // 두 가지의 합이 P일 때 한 가지의 값: 평균은 남는 몫(P - 두 평균의 합)을 분산의 비로 나눈 것, 분산은 va*vb/(va+vb)
    double vs = sa.var + sb.var, rest = (double)P - sa.mu - sb.mu, sd = vs > 0 ? std::sqrt(sa.var * sb.var / vs) : 0, ma = sa.mu + (vs > 0 ? rest * sa.var / vs : 0);
    // P가 합의 구간의 한쪽 끝에 가까우면 원소는 고르게가 아니라 그 끝에 몰려 나온다: 끝에서 잰 여유를 열린 원소들이 나눠 가진 평균 m에 분산 m(m+1)로 보고, 둘 가운데 좁은 쪽을 쓴다
    double lows = (double)(P - a.lo - b.lo), his = (double)(a.hi + b.hi - P), ko = (double)sa.open + (double)sb.open;
    if (ko > 0) { double s = std::min(lows, his), m = s / ko, g = std::sqrt((double)sa.open * (double)sb.open / ko * m * (m + 1)); if (g < sd) { sd = g; ma = lows <= his ? (double)a.lo + m * sa.open : (double)a.hi - m * sa.open; } }
    const Draw how = sa.open == 1 && sb.open == 1 ? Flat : Bell;
    if (k0 >= 0) return {P, std::max(a.lo, P - b.hi), std::min(a.hi, P - b.lo), ma, sd, how};
    return {P, std::max(b.lo, P - a.hi), std::min(b.hi, P - a.lo), (double)P - ma, sd, how}; }
  void nodeFirst(int root) {
    if (!nprep.count(root)) return;
    if (auto it = bunOf.find(root); it != bunOf.end()) { nodeFirstMany(buns[(size_t)it->second.first]); return; }
    if (anyOpen(rnodes[(size_t)root].full)) return;   // 뿌리를 고르지 못했다: 전의 방식
    Lit l0 = openLit(root); if (l0 < 0 || !bigScope(l0)) return;
    vector<int> st{root}; int stuck = 0; const bool sp = nsparse.count(root) != 0; Cand cd;
    while (!st.empty()) {
      int n = st.back(); st.pop_back(); const int k0 = rnodes[(size_t)n].kid[0], k1 = rnodes[(size_t)n].kid[1]; if (k0 < 0 && k1 < 0) continue;
      const Ctx c = ctxOf(n); if (sp) cd = kidCand(k0, k1, c.P);
      if (!nodePick(k0 >= 0 ? k0 : k1, c.A, c.B, c.how, c.m, c.sd, 0, sp ? &cd : nullptr)) continue;
      if (k0 >= 0 && k1 >= 0) { I128 v = c.P - nodeVal(k0); if (!nodePick(k1, v, v)) continue; }
      Lit x = openLit(k0), y = openLit(k1); if (x >= 0 && y >= 0 && sat.group(x) == sat.group(y) && ++stuck > 2) return;   // 갈라지지 않았다. 두 가지를 잇는 제약이 몇 개뿐이면(a[0] < a[499]) 더 아래에서는 갈라지므로 세 번까지는 내려가 본다
      if (k1 >= 0 && y >= 0 && bigScope(y)) st.push_back(k1);
      if (k0 >= 0 && x >= 0 && bigScope(x)) st.push_back(k0); } }
  void nodeFirstFor(const SolveVar& v) {   // v가 든 합마다 한 번씩
    auto it = rleaf.find(&v); if (it == rleaf.end()) return;
    for (auto [n, prev] : it->second) { n = rootOf(n); if (nroots.insert(n).second) nodeFirst(n); } }
  int ask(Lit l) {   // l을 더해도 풀리는가. 풀리면 굳힌다
    if (l == LT) return 1; if (l == LF || sat.fixed(l) == 0) return 0; if (sat.fixed(l) == 1) return 1;
    int r = sat.solve({l}, scopes[sat.group(l)]); if (r == 1) sat.add({l}); return r; }
  void prefer(bool sizing) {   // 꼭 지킬 제약이 풀린 뒤에: randc의 순환, soft, dist의 순서로 지킬 수 있는 것을 굳힌다
    if (!sizing) for (auto& rc : cycs) { if (ask(rc.second) != 1) { sat.add({rc.second ^ 1}); rc.first->newCyc = true; } }   // 남은 값으로는 풀 수 없으면 새 순환을 시작한다 (18.4.2)
    std::stable_sort(softs.begin(), softs.end(), [](const SoftC& a, const SoftC& b) { return a.grp != b.grp ? a.grp < b.grp : a.seq > b.seq; });
    std::unordered_set<const SolveVar*> off;
    for (SoftC& s : softs) {
      if (s.dis) { off.insert(s.vs.begin(), s.vs.end()); continue; }
      bool drop = false; if (!off.empty()) for (const SolveVar* v : s.vs) if (off.count(v)) { drop = true; break; } if (!drop) ask(s.l); }
    for (DistC& d : dists) for (;;) {
      double tot = 0; for (double w : d.w) tot += w; if (tot <= 0) break;
      double r = rnd01() * tot; size_t k = 0; for (size_t i = 0; i < d.w.size(); i++) if (d.w[i] > 0) { k = i; if (r < d.w[i]) break; r -= d.w[i]; }
      if (ask(d.m[k]) == 1) break; d.w[k] = 0; } }
  vector<std::pair<SolveVar*, Lit>> cycs;   // 제약에 나온 randc 변수와 "이번 순환에서 이미 나온 값이 아니다"
  void order(vector<SolveVar*>& ord) {   // randc를 맨 앞에(18.4.2), solve a before b면 a를 b보다 앞에(18.5.10). 나머지 순서는 그대로 둔다
    std::stable_partition(ord.begin(), ord.end(), [](const SolveVar* v) { return v->cyc != nullptr; });
    if (befores.empty()) return;
    std::unordered_map<const SolveVar*, size_t> pos; for (size_t i = 0; i < ord.size(); i++) pos[ord[i]] = i;
    vector<vector<size_t>> nx(ord.size()); vector<int> deg(ord.size(), 0); bool any = false;
    for (auto& e : befores) for (SolveVar* a : e.first) for (SolveVar* b : e.second) { auto ia = pos.find(a), ib = pos.find(b); if (ia == pos.end() || ib == pos.end() || a == b) continue; nx[ia->second].push_back(ib->second); deg[ib->second]++; any = true; }
    if (!any) return;
    std::priority_queue<size_t, vector<size_t>, std::greater<size_t>> q; for (size_t i = 0; i < ord.size(); i++) if (!deg[i]) q.push(i);
    vector<SolveVar*> out; while (!q.empty()) { size_t i = q.top(); q.pop(); out.push_back(ord[i]); for (size_t j : nx[i]) if (!--deg[j]) q.push(j); }
    if (out.size() != ord.size()) { if (once(bloc)) rtWarn(bloc, "the 'solve ... before' constraints form a cycle; the ordering of those variables is ignored"); for (size_t i = 0; i < ord.size(); i++) if (deg[i] > 0) out.push_back(ord[i]); }
    ord.swap(out); }
  // solve-before와 마디 먼저 굳히기(세션 40): 합이나 마디의 값을 먼저 고르면 그 뒤에 정하는 변수의 분포가 달라지므로, "먼저 정할 변수"는 그 전에 값 가운데서 고르게 뽑아야 한다(18.5.10).
  // fr: solve-before의 앞쪽 변수와, 그것보다 먼저 정해야 하는 변수. ord의 앞으로 모은다(앞쪽 변수의 앞에 올 변수는 모두 fr에 있으므로 순서를 어기지 않는다). fr이 다 정해진 뒤에 rootFirst, nodeFirst를 한다.
  // 준비된 합의 원소가 모두 앞쪽 변수면(solve a before m) 그 원소들은 fr에 넣지 않는다: 원소 모두를 함께 고르게 뽑는 것이 곧 합의 해를 고르게 뽑는 것이고, 마디 먼저 굳히기가 그 근사다
  // only(함수 인자 단계, 18.5.12): 인자 변수도 앞쪽 변수로 본다. solve-before가 함께 있으면 인자는 모두 fr에 넣는다(원소 전부가 인자여도 제 범위에서 차례로 고른다)
  void heads(vector<SolveVar*>& ord, std::unordered_set<const SolveVar*>& fr, const vector<SolveVar*>* only) {
    std::unordered_map<const SolveVar*, vector<const SolveVar*>> pred; std::unordered_set<const SolveVar*> first; vector<const SolveVar*> st;
    for (auto& e : befores) for (SolveVar* a : e.first) for (SolveVar* b : e.second) if (a != b) { pred[b].push_back(a); first.insert(a); }
    const bool strict = only && !first.empty(); if (only) first.insert(only->begin(), only->end());
    std::unordered_map<const SolveVar*, vector<int>> rootsOf; std::unordered_set<int> mixed;   // rootsOf: 변수가 원소로 든 준비된 합들(견주기나 뺄셈의 작은 트리는 세지 않는다). mixed: 앞쪽 변수가 아닌 원소가 있는 합
    for (auto& e : rleaf) for (auto [n, prev] : e.second) { n = rootOf(n); if (!nprep.count(n)) continue; if (first.count(e.first)) rootsOf[e.first].push_back(n); else mixed.insert(n); }
    for (const SolveVar* a : first) {
      auto it = rootsOf.find(a); bool whole = !strict && it != rootsOf.end(); if (whole) for (int n : it->second) whole = whole && !mixed.count(n);
      if (!whole && !a->solved && fr.insert(a).second) st.push_back(a); }
    while (!st.empty()) { const SolveVar* v = st.back(); st.pop_back(); if (auto it = pred.find(v); it != pred.end()) for (const SolveVar* p : it->second) if (!p->solved && fr.insert(p).second) st.push_back(p); }
    if (!fr.empty()) std::stable_partition(ord.begin(), ord.end(), [&](const SolveVar* v) { return v->cyc || fr.count(v); }); }
  void cycles() {   // 제약에 나온 randc 변수: 이번 순환에서 이미 나온 값을 막는 절을 스위치 리터럴과 함께 넣어 둔다
    vector<u64> used;
    for (SolveVar& v : vars) if (v.cyc && !v.bits.empty()) {
      used.clear(); randcUsed(*v.cyc, v.ty, used); if (used.empty()) continue; Lit act = sat.newVar(false); vector<int> cl;
      for (u64 u : used) { if (v.w < 64 && u >> v.w) continue; cl.assign(1, act ^ 1); differ(cl, v.bits, u, v.w); sat.addClause(cl); }
      cycs.push_back({&v, act}); } }
  template <class T> void mix(vector<T>& x) { for (size_t i = x.size(); i > 1; i--) std::swap(x[i - 1], x[rnd64() % i]); }   // 순서를 섞는다
  int sample(bool sizing, const vector<SolveVar*>* only = nullptr) {   // sizing: 배열의 크기만 정한다. 크기와 이어지지 않은 묶음은 풀지 않는다. only: 다 풀되 값은 이 변수들만 정한다(함수의 인자)
    vector<SolveVar*> order; std::unordered_set<int> need; if (!sizing) cycles();
    for (SolveVar& v : vars) if (!v.bits.empty()) { if (!sizing) order.push_back(&v); for (u32 i = 1; i < v.w; i++) sat.link(v.bits[0], v.bits[i]); }
    for (SolveVar& v : svars) for (u32 i = 1; i < v.w; i++) sat.link(v.bits[0], v.bits[i]);
    for (SolveArr& a : arrs) if (!a.sz.bits.empty()) { if (!only) order.push_back(&a.sz); for (u32 i = 1; i < 32; i++) sat.link(a.sz.bits[0], a.sz.bits[i]); }
    static const bool nodeOff = getenv("VSIM_CONS_NONODE") != nullptr;   // 검증용: 합의 마디를 먼저 굳히지 않는다(전의 방식)
    const bool stage = !sizing && svars.empty() && !canSort, plain = stage && !only && befores.empty();   // stage는 함수 인자 단계(only)도 포함한다: 인자는 heads가 앞쪽 변수로 다룬다. plain: 순서나 단계가 따로 없는 보통의 호출
    const bool nf = stage && !nodeOff;   // 합의 마디를 먼저 굳힌다. solve-before가 있으면 먼저 정할 변수(heads)를 다 정한 뒤부터
    std::unordered_set<int> big; if (nf) prepAll();   // big: 준비된 합이 든 묶음
    if (plain && prodCalc && softs.empty() && dists.empty() && cycs.empty()) { for (LateP& L : lprods) prodFirst(L); if (!sat.ok) return 0; }   // 첫 풀이의 답을 읽는 것(soft, dist)이나 randc가 있으면 쓰지 않는다
    lazy = lazy && plain && nprep.empty() && !prodUsed;
    for (size_t x = 1; x < sat.vars(); x++) scopes[sat.group(2 * (int)x)].push_back((int)x);
    // 준비된 합이 든 묶음을 모두 적는다. 다른 합이 마디를 굳혀 놓아 처음부터 여러 묶음으로 갈라진 합(앞 절반의 합과 전체의 합)은 뿌리에서 처음 만나는 묶음 하나가 아니다
    for (int r : nprep) { vector<int> st{r}; while (!st.empty()) { const RNode& N = rnodes[(size_t)st.back()]; st.pop_back(); for (Lit l : N.bits) if (sat.fixed(l) < 0) { big.insert(sat.group(l)); break; } for (int c : N.kid) if (c >= 0) st.push_back(c); } }
    for (SolveVar& v : vars) if (!v.bits.empty()) members[sat.group(v.bits[0])].push_back(&v);
    for (SolveVar& v : svars) members[sat.group(v.bits[0])].push_back(&v);
    for (SolveArr& a : arrs) if (!a.sz.bits.empty()) members[sat.group(a.sz.bits[0])].push_back(&a.sz);
    if (sizing) for (SolveVar* v : order) need.insert(sat.group(v->bits[0]));
    const bool lateFirst = lazy && cycs.empty() && softs.empty() && dists.empty();   // 첫 풀이의 답을 읽는 것(prefer)이 없으면 첫 풀이도 미룬다
    if (lazy) { for (Lit l : tough) if (sat.fixed(l) < 0) hardScope.insert(sat.group(l)); for (auto& s : scopes) if (s.second.size() >= LazyMin) { orderGraph(); break; } }   // 그래프는 확인을 미루는 묶음(pick1)만 쓰고, 묶음은 이 뒤로 줄기만 한다
    std::unordered_set<int> guided; if (!sizing && !only && !svars.empty()) guide(guided);   // 정렬된 쪽의 값을 셈으로 뽑아 이미 푼 묶음
    for (auto& s : scopes) if (s.second.size() > 1 && (!sizing || need.count(s.first)) && !guided.count(s.first)) {
      if (lateFirst) { virgin.insert(s.first); continue; }
      int r = firstSolve(s.second, big.count(s.first) != 0, canSort ? 4000 : prodUsed ? 2000 : 0); if (r < 0 && canSort) return 3;   // 셈으로 굳힌 값이 막다른 길이면 오래 끌지 않는다
      if (r != 1) return r; }
    auto bad = [&] { return firstFail != 1 ? firstFail : 4; };   // 미룬 확인이 실패했을 때 돌려줄 값
    mix(order);
    std::stable_sort(order.begin(), order.end(), [](const SolveVar* a, const SolveVar* b) { return a->w > b->w; });   // 값이 많은 변수부터 정한다
    if (!idxVars.empty()) std::stable_partition(order.begin(), order.end(), [&](const SolveVar* v) { return idxVars.count(v) != 0; });
    this->order(order); std::unordered_set<const SolveVar*> front; if (nf && (only || !befores.empty()) && !nprep.empty()) heads(order, front, only);
    prefer(sizing); if (!guided.empty()) settle();
    // unique와 합의 정렬된 쪽(sortedView의 d): 원소의 후보가 연달아 한도를 넘겨 미뤄지면(합이 빠듯하다) d를 먼저 정한다. 그 뒤의 원소는 정해진 값들의 순열이라 전파로 풀린다. 미뤄지는 원소가 없으면 d는 정하지 않는다(값이 필요 없다)
    vector<SolveVar*> sv; if (!sizing && !only) { for (SolveVar& v : svars) sv.push_back(&v); mix(sv); }
    auto sorted = [&] { for (SolveVar* v : sv) if (!v->solved) pick(*v, false, false); sv.clear(); };
    if (only) { std::unordered_set<const SolveVar*> keep(only->begin(), only->end()); order.erase(std::remove_if(order.begin(), order.end(), [&](SolveVar* v) { return !keep.count(v); }), order.end()); }
    vector<SolveVar*> late; bool may = !sizing && befores.empty() && order.size() > 1;   // 순서가 정해져 있으면(solve before, randc) 미루지 않는다
    bool rooted = !nf; auto roots = [&] { if (rooted) return; rooted = true; for (size_t i = 0; i < rnodes.size(); i++) if (rnodes[i].up < 0 && nprep.count((int)i)) rootFirst((int)i); };
    if (front.empty()) roots();
    size_t tried = 0; for (SolveVar* v : order) { if (nf && !v->cyc && !v->solved && !front.count(v)) { roots(); nodeFirstFor(*v); } tried++; if (!pick(*v, sizing, may && !v->cyc)) { late.push_back(v); if (late.size() >= 3 && 2 * late.size() >= tried) { if (canSort) return 3; sorted(); } } if (lazyBad) return bad(); }
    if (!late.empty()) sorted(); for (SolveVar* v : late) { pick(*v, sizing, false); if (lazyBad) return bad(); }
    while (!stale.empty() || !virgin.empty()) { int k = stale.empty() ? *virgin.begin() : *stale.begin(); if (!fresh(k, scopes[k])) return bad(); }   // 확인을 미룬 묶음과 아직 풀지 않은 묶음을 한 번씩 푼다
    if (sizing) for (SolveArr& a : arrs) if (a.pend) { a.sized = true; a.n = a.sz.solved ? (u32)a.sz.out.a : (u32)a.at->g->size(); }   // 크기를 쓴 제약이 모두 미뤄졌으면 지금 크기로 굳힌다
    return sat.ok ? 1 : 0; }
};
}

namespace {
struct Poked {   // 먼저 정한 변수의 값을 푸는 동안만 그 자리에 써 둔다(함수가 읽는다). 끝나면 되돌린다: 값을 쓰는 일은 randomize()가 한다
  vector<std::pair<Value*, Value>> old;
  void put(SolveVar& v) {
    Value& d = *v.at; if (d.k != VK::Int) return; bool had = false; for (auto& o : old) if (o.first == &d) { had = true; break; } if (!had) old.push_back({&d, d});
    if (v.lsb == 0 && v.w == d.w) { d = v.out; return; }
    u64* q = d.words(); u32 n = nW(d.w); const u64* c = v.out.words();
    for (u32 i = 0; i < v.w; i++) { u64 p = (u64)v.lsb + i, m = 1ull << (p % 64); if (c[i / 64] >> (i % 64) & 1) q[p / 64] |= m; else q[p / 64] &= ~m; q[n + p / 64] &= ~m; } }
  ~Poked() { for (size_t i = old.size(); i-- > 0;) *old[i].first = std::move(old[i].second); }
};
static void valuesIn(const Value* v, std::unordered_set<const Value*>& out) { out.insert(v); if (v->k == VK::Agg) eachElem(v->g, [&](Value& e) { valuesIn(&e, out); }); }
}

int solveCons(vector<SolveVar>& vars, vector<SolveArr>& arrs, const vector<ConsUse>& uses, u64* rng, SrcLoc at, bool quiet, const vector<SizeSet>* tried, string* why, vector<SolveVar>* held) {
  for (SolveArr& a : arrs) { a.pend = false; a.sz.solved = false; }
  Poked poked;
  if (held) for (const SolveVar& h : *held) for (SolveVar& v : vars) if (v.at == h.at && v.lsb == h.lsb && v.w == h.w) { v.pre = v.solved = true; v.out = h.out; v.newCyc = h.newCyc; poked.put(v); break; }   // 앞선 호출(배열의 크기를 정하기 전)에서 먼저 정한 변수
  static const bool sortedFirst = getenv("VSIM_CONS_SORTED") != nullptr;   // 검증용: unique와 합의 정렬된 쪽을 처음부터 쓴다(작은 제약은 어려워지지 않아 켜지지 않는다. tools/fuzz_cons.py --uq를 이렇게도 돌린다)
  // 지난 호출에서 정렬된 쪽의 값을 셈으로 뽑아 풀었으면(CS::guide) 이번에는 처음부터 정렬된 쪽으로 편다: 먼저 없이 풀어 보는 한도만큼(conflict 7500개)을 아낀다. 처음부터 켰는데 셈으로 뽑지 못했으면 다음에는 다시 두 단계로 간다
  static std::map<vector<u64>, bool> guidedLast; vector<u64> gkey; for (const ConsUse& u : uses) gkey.push_back((u64)(uintptr_t)u.p);
  if (guidedLast.size() > 256 && !guidedLast.count(gkey)) guidedLast.clear();
  bool& guidedBefore = guidedLast[gkey];
  bool sorted = sortedFirst || guidedBefore;
  static const bool lazyOn = getenv("VSIM_CONS_NOLAZY") == nullptr;   // 검증용: 확인을 미루지 않는다(전의 방식)
  bool lazy = lazyOn, prodCalc = true;
  for (int pass = 0;; pass++) {   // 원소를 이미 본 배열의 크기가 뒤에서 난수로 쓰이면(redo) 그 배열을 미루도록 하고 처음부터 다시 편다
    const u64 rng0 = *rng;   // 미룬 확인이 실패하면 난수 상태를 이 자리로 되돌리고 미루지 않고 다시 푼다: 그 결과는 처음부터 미루지 않은 것과 같다
    CS s(vars, arrs, rng); const CItem* bad = nullptr; bool sizing = false; s.useSorted = sorted; s.lazy = lazy; s.prodCalc = prodCalc;
    Memo* memo = memoFor(uses, pass, vars, arrs); if (memo) s.sat.begin(&memo->tape);
    for (const ConsUse& u : uses) {
      Frame* f = u.f ? u.f : newFrame(u.p->fi, nullptr, u.self); s.p = u.p; s.f = f; s.grp = u.f ? 0 : u.rank + 1;
      for (CItem* it : u.p->items) { Lit l = s.item(it); if (l == LF && !bad) bad = it; s.sat.add({l}); }
      if (!u.f) release(f); }
    s.sortedView();
    if (memo) { s.sat.commit(); memoTrim(memo); }
    if (s.redo) continue;
    s.lateSums(); s.lateProds();
    int r = 1;
    if (!s.waits.empty()) {   // 함수의 인자인 변수를 나머지 제약으로 먼저 정해 상태로 굳히고 다시 편다 (18.5.12)
      vector<SolveVar*> now = s.stage();
      for (SolveVar* v : now) s.bitsOf(*v);
      r = bad || !s.sat.ok ? 0 : s.sample(false, &now);
      if (r == 1) { for (SolveVar* v : now) { v->pre = true; poked.put(*v); } continue; } }
    for (SolveArr& a : arrs) sizing = sizing || a.pend;
    if (sizing && tried) for (const SizeSet& t : *tried) {   // 이미 해 본 크기 조합은 다시 고르지 않는다
      vector<int> cl; bool all = true;
      for (auto& e : t) { SolveArr* a = s.randArr(e.first); if (!a) { all = false; break; } if (a->sz.bits.empty()) continue; CS::differ(cl, a->sz.bits, e.second, 32); }
      if (all) s.sat.addClause(cl); }
    if (r == 1) r = bad || !s.sat.ok ? 0 : s.sample(sizing);
    if (sorted && !sizing) guidedBefore = !s.permOf.empty();
    if (s.prodUsed && r != 1 && r != 3) { prodCalc = false; *rng = rng0; for (SolveVar& v : vars) if (!v.pre) v.solved = false; continue; }   // 곱의 마디를 셈으로 굳힌 값이 다른 제약과 맞지 않았다: 그 방식을 끄고 난수를 되돌려 다시 푼다
    if (r == 3 || r == 4) {   // 3: unique와 합이 빠듯하다. 정렬된 쪽을 두고 다시 편다(sortedView). 4: 확인을 미룬 값이 막다른 길이었다. 난수를 되돌리고 미루지 않고 다시 푼다
      if (r == 3) sorted = true; else { lazy = false; *rng = rng0; }
      for (SolveVar& v : vars) if (!v.pre) v.solved = false; continue; }
    if (r == 1 && sizing && held) {   // 크기가 바뀔 배열 안의 변수는 자리가 달라지므로 넘기지 않는다(크기를 정한 뒤 다시 정한다)
      held->clear(); std::unordered_set<const Value*> moved; bool any = false; for (SolveVar& v : vars) any = any || v.pre;
      if (any) for (SolveArr& a : arrs) if (a.sized) valuesIn(a.at, moved);
      for (SolveVar& v : vars) if (v.pre && !moved.count(v.at)) { held->push_back(v); held->back().bits.clear(); } }
    if (r == 1) return sizing ? 2 : 1;
    for (SolveVar& v : vars) v.solved = false;
    string msg;
    if (r < 0) msg = "randomize() failed: the constraint solver gave up (the constraints are too hard)";
    else if (!quiet) msg = bad ? strf("randomize() failed: the constraint at %s cannot be satisfied%s", locStr(bad->loc).c_str(), s.sawX ? " (an expression has x or z bits)" : "") : string("randomize() failed: the constraints cannot be satisfied together");
    if (why) *why = msg; else if (!msg.empty()) rtWarn(at, "%s", msg.c_str());
    return 0; }
}
