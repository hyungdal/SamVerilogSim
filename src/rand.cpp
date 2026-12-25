// 난수화 (IEEE 1800-2017 18장): rand/randc 변수, randomize(), std::randomize(), rand_mode(), constraint_mode(), 객체의 난수 상태.
// 제약(constraint 블록과 randomize() with)은 cons.cpp가 푼다. 제약에 나오지 않는 변수는 여기서 바로 값을 고른다.
#include "cons.h"
using namespace ast;

enum { RK_OBJ, RK_SCOPE, RK_MODE, RK_CMODE, RK_SRANDOM, RK_GETSTATE, RK_SETSTATE };   // BO::Randomize인 BX의 n
static const Atom aRandomize = intern("randomize"), aPre = intern("pre_randomize"), aPost = intern("post_randomize"), aRandMode = intern("rand_mode"),
  aConsMode = intern("constraint_mode"), aSrandom = intern("srandom"), aGetState = intern("get_randstate"), aSetState = intern("set_randstate");
bool randBuiltin(Atom n) { return n == aPre || n == aPost || n == aRandMode || n == aConsMode || n == aSrandom || n == aGetState || n == aSetState; }

struct RandCall {   // BO::Randomize인 BX의 aux
  bool checker = false, hasList = false; vector<Symbol*> list;                    // randomize(null), randomize(a, b) (18.11)
  vector<Item*>* cons = nullptr; Expr* withIds = nullptr; Scope* sc = nullptr;    // with 절과 그 스코프
  ConsProg* prog = nullptr; Signal* self = nullptr;                               // 바인딩한 with 절. self: 그 안에서 난수화하는 객체를 가리키는 숨은 변수
  Symbol* var = nullptr; vector<BX*> steps;                                       // rand_mode의 대상 변수와 그 안의 원소·멤버
  Atom cname = nullptr;                                                           // constraint_mode의 대상(없으면 전부)
};

// ---------------------------------------------------------------- 선언 검사
// rand로 쓸 수 없는 형이면 이유를 돌려준다 (18.4). scopeVar: std::randomize의 인자
static const char* randBad(const Type* t, bool randc, bool scopeVar = false) {
  switch (t->k) {
    case Type::Int: case Type::Enum: case Type::PStruct: case Type::PArray: return randc && t->w > 64 ? "a randc variable cannot be wider than 64 bits" : nullptr;
    case Type::Fixed: case Type::Dyn: case Type::Queue: case Type::Assoc: return randBad(t->el, randc, scopeVar);
    case Type::Class: return scopeVar ? "an object handle cannot be randomized by std::randomize()" : randc ? "an object handle cannot be randc" : nullptr;
    case Type::Struct:
      if (t->isUnion) return "an unpacked union cannot be random"; if (randc) return "an unpacked structure cannot be randc";
      for (const Field& f : t->f) if (f.rand || f.randc) if (const char* m = randBad(f.ty, f.randc, scopeVar)) return m;
      return nullptr;
    default: return scopeVar ? "only integral types, arrays and unpacked structures can be randomized" : "only integral types, arrays, unpacked structures and object handles can be random";
  }
}
static bool isCons(const Symbol* y) { return y->k == Symbol::Specparam && y->item && y->item->k == IK::Constraint; }
void Elab::randChecks(ClassType* c) {
  for (Symbol* y : c->scope->order) {
    if (y->k == Symbol::Prop && y->vd && (y->vd->rand || y->vd->randc) && y->ty) { if (const char* m = randBad(y->ty, y->vd->randc)) err(y->loc, "'%s': %s", y->name->c_str(), m); }
    else if (y->k == Symbol::Func && (y->name == aRandomize || y->name == aRandMode || y->name == aConsMode)) err(y->loc, "%s() is a built-in method and cannot be overridden", y->name->c_str());   // 18.6.3, 18.8, 18.9
    else if (y->k == Symbol::Func && (y->name == aPre || y->name == aPost)) { FuncInfo* f = y->fn; if (f->isTask || f->isStatic || !f->decl->ports.empty()) err(y->loc, "%s() must be a non-static function without arguments", y->name->c_str()); }   // 18.6.2
    else if (isCons(y)) {
      ConstraintDecl* d = y->item->cons;
      bindClassCons(c, y);
      if (d->pure) { if (!c->isVirtual) err(y->loc, "pure constraint '%s' is only allowed in a virtual class", y->name->c_str()); }
      else if (!d->hasBody) { if (d->isExtern) err(y->loc, "extern constraint '%s' of class '%s' has no definition", y->name->c_str(), c->name->c_str()); else warnAt(y->loc, "constraint '%s' has no definition and is treated as an empty constraint", y->name->c_str()); }   // 18.5.1
    }
  }
  if (!c->isVirtual) for (auto& ci : c->cons) if (ci.d->pure && ci.cls != c) err(c->decl->loc, "class '%s' must implement pure constraint '%s'", c->name->c_str(), ci.name->c_str());   // 18.5.2
}

// ---------------------------------------------------------------- 바인딩
static BX* arg1(Elab* E, Expr* call, size_t na, const char* what, Type* t, Scope* s, SrcLoc l) {
  if (na != 1 || !call->a[1]) { E->err(l, "%s(): wrong number of arguments", what); throw CompileError{}; } return E->assignConv(E->bind(call->a[1], s), t, l, "argument");
}
BX* Elab::bindRandomize(BX* obj, Expr* call, Scope* s) {
  SrcLoc l = call ? call->loc : obj->loc; size_t na = call ? call->a.size() - 1 : 0; auto* rc = new RandCall; rc->sc = s; if (call) { rc->cons = call->cons; rc->withIds = call->with; }
  bool scope = false;
  if (!obj) {   // std::randomize, 또는 이름만 쓴 randomize: 클래스의 메서드 안에서는 this.randomize (18.12)
    if (call->a[0]->k == EK::Scope) scope = true;
    else { Scope* q = s; for (; q; q = q->lex) { if (q->k == Scope::Func && q->fn && q->fn->isStatic) { q = nullptr; break; } if (q->k == Scope::Class) break; } if (q) obj = thisRef(s, l); else scope = true; } }
  if (scope) {
    BX* b = mk(BO::Randomize, tyInt, l); b->n = RK_SCOPE; b->aux = rc; if (rc->cons) rc->prog = bindWithCons(*rc->cons, nullptr, nullptr, s, rc->self, l);
    for (size_t i = 1; i <= na; i++) {
      Expr* a = call->a[i]; if (!a) { err(l, "std::randomize(): empty argument"); throw CompileError{}; }
      BX* v = bind(a, s); if (!isLv(v)) { err(a->loc, "std::randomize(): the argument must be a variable"); throw CompileError{}; }
      BX* r = v; while (r->op == BO::Sel || r->op == BO::Elem || r->op == BO::Field || r->op == BO::Slice) r = r->k[0];
      if (r->op == BO::Sig && r->sym && r->sym->k == Symbol::Net) { err(a->loc, "std::randomize(): '%s' is a net", r->sym->name->c_str()); throw CompileError{}; }
      if (r->sym && r->sym->isConst) { err(a->loc, "std::randomize(): '%s' is a constant", r->sym->name->c_str()); throw CompileError{}; }
      if (const char* m = randBad(v->ty, false, true)) { err(a->loc, "std::randomize(): %s", m); throw CompileError{}; }
      if (v->ty->k == Type::Struct) { bool any = false; for (const Field& f : v->ty->f) any = any || f.rand || f.randc; if (!any) warnAt(a->loc, "std::randomize(): the structure has no rand members, so nothing is randomized"); }
      noteW(procW, v, a->loc); b->k.push_back(v); }
    return b; }
  if (obj->ty->k != Type::Class || obj->op == BO::TypeR) { err(l, "randomize() needs an object"); throw CompileError{}; }
  ClassType* c = obj->ty->cls; if (c->layout == 0) layout(c);
  BX* b = mk(BO::Randomize, tyInt, l, {obj}); b->n = RK_OBJ; b->aux = rc; if (rc->cons) rc->prog = bindWithCons(*rc->cons, rc->withIds, c, s, rc->self, l);
  if (na == 1 && call->a[1] && call->a[1]->k == EK::Null) { rc->checker = true; return b; }
  for (size_t i = 1; i <= na; i++) {   // 이 호출에서 난수로 삼을 속성 이름 (18.11)
    Expr* a = call->a[i]; if (!a || a->k != EK::Ident) { err(a ? a->loc : l, "randomize(): the arguments must be names of properties of the object"); throw CompileError{}; }
    Symbol* y = findMember(c, a->name); if (!y || y->k != Symbol::Prop) { err(a->loc, "randomize(): '%s' is not a property of class '%s'", a->name->c_str(), c->specName.c_str()); throw CompileError{}; }
    checkAccess(y->isLocalAcc, y->isProt, y->cls, *a->name, s, a->loc); resolve(y);
    if (const char* m = randBad(y->ty, y->vd->randc)) { err(a->loc, "randomize(): '%s': %s", a->name->c_str(), m); throw CompileError{}; }
    if (y->isConst) { err(a->loc, "randomize(): '%s' is a constant", a->name->c_str()); throw CompileError{}; }
    rc->list.push_back(y); rc->hasList = true; }
  return b;
}
BX* Elab::randMethod(BX* o, const string& n, Expr* call, Scope* s) {
  SrcLoc l = call ? call->loc : o->loc; Atom name = intern(n); size_t na = call ? call->a.size() - 1 : 0;
  if (name == aRandomize) return bindRandomize(o, call, s);
  if (name == aPre || name == aPost) { if (na) { err(l, "%s(): wrong number of arguments", n.c_str()); throw CompileError{}; } return mk(BO::Null, tyVoid, l); }   // 정의하지 않은 클래스의 것은 아무 일도 하지 않는다 (18.6.2)
  auto* rc = new RandCall; BX* b = mk(BO::Randomize, tyVoid, l); b->aux = rc;
  if (name == aSrandom) { b->n = RK_SRANDOM; b->k = {o, arg1(this, call, na, "srandom", tyInt, s, l)}; return b; }
  if (name == aSetState) { b->n = RK_SETSTATE; b->k = {o, arg1(this, call, na, "set_randstate", tyString, s, l)}; return b; }
  if (name == aGetState) { if (na) { err(l, "get_randstate(): wrong number of arguments"); throw CompileError{}; } b->n = RK_GETSTATE; b->ty = tyString; b->k = {o}; return b; }
  if (na > 1) { err(l, "%s(): wrong number of arguments", n.c_str()); throw CompileError{}; }
  if (!na) b->ty = tyInt;   // 인자가 없으면 지금 상태를 돌려주는 함수
  if (name == aConsMode) {   // 18.9
    b->n = RK_CMODE;
    if (o->op == BO::ModR && o->sym && isCons(o->sym)) { rc->cname = o->sym->name; b->k = {o->k.empty() ? thisRef(s, l) : o->k[0]}; }
    else if (o->ty->k == Type::Class && o->op != BO::TypeR) { if (!na) { err(l, "constraint_mode() used as a function needs a constraint name"); throw CompileError{}; } b->k = {o}; }
    else { err(l, "constraint_mode() needs an object or a constraint"); throw CompileError{}; }
    if (na) b->k.push_back(arg1(this, call, na, "constraint_mode", tyBit, s, l)); return b; }
  // rand_mode (18.8): 대상이 rand 변수(또는 그 원소, 멤버)면 그 변수의 상태, 아니면 객체의 모든 rand 변수
  b->n = RK_MODE; BX* r = o; while (r->op == BO::Elem || r->op == BO::Field) { rc->steps.insert(rc->steps.begin(), r); r = r->k[0]; }
  Symbol* y = (r->op == BO::Prop || r->op == BO::Sig) && r->sym && r->sym->k == Symbol::Prop ? r->sym : nullptr;
  if (y && y->vd && (y->vd->rand || y->vd->randc)) {
    for (BX* q : rc->steps) if (q->op == BO::Field) { const Type* st = q->k[0]->ty; const Field& f = st->f[(size_t)q->n]; if (st->k != Type::Struct || st->isUnion || !(f.rand || f.randc)) { err(l, "rand_mode(): member '%s' is not declared rand", f.name->c_str()); throw CompileError{}; } }
    if (!na && o->ty->aggr()) { err(l, "rand_mode() used as a function needs a single variable, not an unpacked array or structure"); throw CompileError{}; }
    rc->var = y; if (r->op == BO::Prop) b->k = {r->k[0]}; }
  else if (o->ty->k == Type::Class && o->op != BO::TypeR) { rc->steps.clear(); if (!na) { err(l, "rand_mode() used as a function needs a random variable"); throw CompileError{}; } b->k = {o}; }
  else { if (y) err(l, "rand_mode(): '%s' is not declared rand or randc", y->name->c_str()); else err(l, "rand_mode() needs an object or a random variable"); throw CompileError{}; }
  if (na) b->k.push_back(arg1(this, call, na, "rand_mode", tyBit, s, l)); return b;
}

// ---------------------------------------------------------------- 실행
struct RandVar { Symbol* y; bool randc; Lx* lx; };   // lx: 정적 속성의 자리. 객체의 속성은 p[y->idx]
struct RandInfo { vector<RandVar> vars; FuncInfo *pre = nullptr, *post = nullptr; };   // 클래스의 rand 변수(기반 클래스의 것부터)와 pre/post_randomize
struct RandRt { bool checker = false, hasList = false; vector<RandVar> list; ConsProg* with = nullptr; Signal* self = nullptr; };
struct PathStep { int field = -1; IdxEv idx; Ex* key = nullptr; bool keySg = false; const Type* at = nullptr; };
static RandState gStatic;   // 정적 속성의 rand_mode와 randc 순환, 정적 제약의 constraint_mode (18.5.11, 18.8)

static RandVar mkVar(Symbol* y, Scope* from) { gElab->resolve(y); return {y, y->vd->randc, y->sig ? gElab->lowerL(gElab->symRef(y, y->loc, from)) : nullptr}; }
static RandInfo* randInfo(ClassType* c) {
  if (c->randInfo) return (RandInfo*)c->randInfo; auto* r = new RandInfo; c->randInfo = r; if (c->layout == 0) gElab->layout(c);
  vector<ClassType*> chain; for (ClassType* k = c; k; k = k->base) chain.insert(chain.begin(), k);
  for (ClassType* k : chain) for (Symbol* y : k->scope->order) if (y->k == Symbol::Prop && y->vd && (y->vd->rand || y->vd->randc)) r->vars.push_back(mkVar(y, k->scope));
  r->pre = gElab->findFunc(c, aPre); r->post = gElab->findFunc(c, aPost); return r;
}
static ClassObj* objOf(Ex* e, Frame* f, SrcLoc l, Value& hold) { const Value* p = e->evp(f, hold); if (p->k != VK::Obj || !p->o) nullDeref(l); if (p != &hold) hold = *p; return (ClassObj*)hold.o; }
static void varLoc(ClassObj* o, const RandVar& v, Loc& L) { if (v.lx) { v.lx->loc(nullptr, L); return; } L.v = &o->p[v.y->idx]; L.w = v.y->ty->w; L.wl = &o->waiters; L.hold = o; }
static RandState* stateOf(ClassObj* o, const Symbol* y) { if (y->sig) return &gStatic; if (!o->rs) o->rs = new RandState; return o->rs; }

// rand_mode의 상태는 "변수[원소].멤버" 꼴의 경로로 둔다. 경로에 없으면 바깥 것을 따르고, 변수에도 없으면 켜져 있다
static string varKey(const Symbol* y) { return y->sig ? strf("s%p", (const void*)y) : strf("p%u", y->idx); }
static string keyText(const AKey& k) { if (!k.isStr) return strf("[k%llx]", (unsigned long long)k.v); string s = "[s"; for (unsigned char ch : k.s) s += strf("%02x", ch); return s + "]"; }
static void setMode(RandState* st, const string& key, bool on) {   // 그 아래 원소에 따로 둔 상태는 지운다
  for (auto it = st->mode.lower_bound(key); it != st->mode.end() && !it->first.compare(0, key.size(), key);) { char c = it->first.size() > key.size() ? it->first[key.size()] : 0; if (!c || c == '[' || c == '.') it = st->mode.erase(it); else ++it; }
  st->mode[key] = on;
}
static bool getMode(const RandState* st, string key) {
  if (st) for (;;) { auto it = st->mode.find(key); if (it != st->mode.end()) return it->second; size_t p = key.find_last_of("[."); if (p == string::npos) break; key.resize(p); } return true;
}
static bool pathKey(Frame* f, const vector<PathStep>& ps, string& key) {
  for (auto& s : ps) {
    if (s.field >= 0) { key += strf(".%d", s.field); continue; }
    if (s.key) { Value q; const Value* kv = s.key->evp(f, q); if (kv->k == VK::Int && kv->hasX()) return false; key += keyText(mkKey(*kv, s.keySg)); continue; }
    i64 k; if (!s.idx.get(f, k)) return false; if (s.at->k == Type::Fixed) k = s.at->pos(k); if (k < 0) return false; key += strf("[%lld]", (long long)k); }
  return true;
}
static Atom consKey(const ConstraintInfo& ci) { return ci.isStatic ? intern(strf("%d::%s", ci.cls->id, ci.name->c_str())) : ci.name; }
static bool consOn(const ClassObj* o, const ConstraintInfo& ci) { const RandState* st = ci.isStatic ? &gStatic : o->rs; if (!st) return true; auto it = st->cons.find(consKey(ci)); return it == st->cons.end() || it->second; }
static void consSet(ClassObj* o, const ConstraintInfo& ci, bool on) { RandState* st = &gStatic; if (!ci.isStatic) { if (!o->rs) o->rs = new RandState; st = o->rs; } st->cons[consKey(ci)] = on; }

struct RCtx { u64* rng; vector<Value> objs; std::unordered_set<ClassObj*> seen; };   // rng: 맨 위 객체(std::randomize는 스레드)의 난수 상태
static u64 rnd64(RCtx& cx) { u64 h = rngNext(cx.rng); return h << 32 | rngNext(cx.rng); }
static void permInit(RandCycle& c, u64 n) { if (c.perm.size() != n) { c.perm.resize(n); for (u64 i = 0; i < n; i++) c.perm[i] = i; c.pos = 0; } }   // 순열의 앞쪽 pos개가 이번 순환에서 지나온 값이다
static u64 cycleNext(RCtx& cx, RandCycle& c, u64 n) {   // randc: 값 n개(0이면 2^64개)를 다 지날 때까지 같은 값을 다시 내지 않는다 (18.4.2)
  if (n && n <= 65536) { permInit(c, n); if (c.pos == n) c.pos = 0; size_t j = c.pos + rnd64(cx) % (n - c.pos); std::swap(c.perm[c.pos], c.perm[j]); return c.perm[c.pos++]; }
  if (n && c.used.size() >= n) c.used.clear(); for (;;) { u64 v = n ? rnd64(cx) % n : rnd64(cx); if (c.used.insert(v).second) return v; }
}
void randcUsed(const RandCycle& c, const Type* t, vector<u64>& out) {
  bool en = t->k == Type::Enum; for (size_t i = 0; i < c.pos && i < c.perm.size(); i++) { if (!en) out.push_back(c.perm[i]); else if (c.perm[i] < t->en.size()) out.push_back(t->en[c.perm[i]].v.a); }
  if (c.perm.empty()) out.insert(out.end(), c.used.begin(), c.used.end());
}
void randcTake(RandCycle& c, const Type* t, u64 v, bool restart) {   // cycleNext와 같은 꼴로 적는다: 값이 65536개 이하면 순열의 앞쪽이 지나온 값이다
  bool en = t->k == Type::Enum; u64 n = en ? t->en.size() : t->w >= 64 ? 0 : 1ull << t->w;
  if (en) { u64 k = 0; while (k < n && t->en[k].v.a != v) k++; if (k == n) return; v = k; }
  if (n && n <= 65536) {
    permInit(c, n); if (restart || c.pos >= n) c.pos = 0;
    for (size_t j = c.pos; j < n; j++) if (c.perm[j] == v) { std::swap(c.perm[c.pos], c.perm[j]); c.pos++; break; } return; }
  if (restart || (n && c.used.size() >= n)) c.used.clear(); c.used.insert(v);
}
static Value randBits(RCtx& cx, const Type* t, RandCycle* cy) {   // x와 z가 없는 값. enum은 이름 있는 값 가운데서 고른다
  if (t->k == Type::Enum) { size_t n = t->en.size(); if (!n) return Value::mkInt(t->w, 0); return t->en[cy ? cycleNext(cx, *cy, n) : rnd64(cx) % n].v; }
  u32 w = t->w; if (cy) return Value::mkInt(w, cycleNext(cx, *cy, w >= 64 ? 0 : 1ull << w)); if (w <= 32) return Value::mkInt(w, rngNext(cx.rng)); if (w <= 64) return Value::mkInt(w, rnd64(cx));
  Value v = Value::mkInt(w, 0); u64* p = v.words(); for (u32 i = 0; i < nW(w); i++) p[i] = rnd64(cx); p[nW(w) - 1] &= topMask(w); return v;
}
using Leaf = std::function<void(Value&, const Type*, bool, const string&)>;
using ArrLeaf = std::function<void(Value&, const Type*)>;
// 변수 v(형 t)를 내려가며 켜져 있는 난수 자리(정수, 핸들)마다 leaf를 부른다. modes: rand_mode 상태(없으면 모두 켜짐). arr: 켜져 있는 동적 배열·큐마다 부른다
static void walk(Value& v, const Type* t, bool randc, const RandState* modes, string& key, bool on, const Leaf& leaf, const ArrLeaf* arr = nullptr) {
  if (modes && !modes->mode.empty()) { auto it = modes->mode.find(key); if (it != modes->mode.end()) on = it->second; }
  size_t n = key.size();
  switch (t->k) {
    case Type::Fixed: case Type::Dyn: case Type::Queue: if (v.k != VK::Agg) return; if (arr && on && t->k != Type::Fixed) (*arr)(v, t);
      for (size_t i = 0; i < v.g->size(); i++) { key += strf("[%zu]", i); walk(v.g->at(i), t->el, randc, modes, key, on, leaf, arr); key.resize(n); } return;
    case Type::Assoc: if (v.k != VK::Agg) return; for (auto& e : *v.g->m) { key += keyText(e.first); walk(e.second, t->el, randc, modes, key, on, leaf, arr); key.resize(n); } return;
    case Type::Struct: if (v.k != VK::Agg || t->isUnion) return; for (size_t i = 0; i < t->f.size(); i++) if (t->f[i].rand || t->f[i].randc) { key += strf(".%zu", i); walk(v.g->v[i], t->f[i].ty, t->f[i].randc, modes, key, on, leaf, arr); key.resize(n); } return;
    default: if (on) leaf(v, t, randc, key); return;
  }
}
// 제약이 크기를 정한 배열 (18.5.8.1, 18.4): 그 크기로 맞춘다. 줄면 뒤쪽을 버리고 늘면 기본값을 채운다(객체는 만들지 않는다). 풀이에 실패하면 되돌린다
struct Resized {
  std::unordered_set<const Value*> fixed; vector<std::pair<Value*, Value>> undo;
  ArrLeaf note(vector<SolveArr>& arrs) { return [this, &arrs](Value& v, const Type* t) { SolveArr a; a.at = &v; a.ty = t; a.fixed = fixed.count(&v) != 0; arrs.push_back(std::move(a)); }; }
  void apply(vector<SolveArr>& arrs) {
    for (SolveArr& a : arrs) if (a.sized) { undo.push_back({a.at, *a.at}); Agg* g = a.at->g; g->norm(); if (a.n < g->v.size()) g->v.resize(a.n); else { g->v.reserve(a.n); while (g->v.size() < a.n) g->v.push_back(defVal(a.ty->el)); } fixed.insert(a.at); } }
  void restore() { for (size_t i = undo.size(); i-- > 0;) *undo[i].first = std::move(undo[i].second); undo.clear(); fixed.clear(); }
};
// 제약을 푼다. collect가 난수 변수의 자리와 난수 배열을 알려 준다. 풀이기가 배열의 크기를 정하면(2) 배열을 그 크기로 맞추고 원소를 다시 알려 준 뒤 이어서 푼다.
// 크기를 원소보다 먼저 정하므로 그 크기로는 원소를 풀 수 없을 수 있다(크기 2에 합 20). 그러면 배열을 되돌리고 그 크기 조합을 빼고 다시 한다(16번까지)
static bool solveAll(vector<SolveVar>& sv, const vector<ConsUse>& uses, u64* rng, SrcLoc l, bool quiet, const std::function<void(const ArrLeaf*)>& collect) {
  Resized rz; vector<SolveArr> arrs; vector<SizeSet> tried; string why;
  for (int attempt = 0;; attempt++) {
    int ok, round = 0; SizeSet first; string msg; vector<SolveVar> held;
    do {
      sv.clear(); arrs.clear(); ArrLeaf note = rz.note(arrs); collect(&note);
      ok = solveCons(sv, arrs, uses, rng, l, quiet, round ? nullptr : &tried, &msg, &held);
      if (ok == 2) { if (!round) for (SolveArr& a : arrs) if (a.sized) first.push_back({a.at, a.n}); rz.apply(arrs); }
      round++;
    } while (ok == 2);
    if (ok == 1) return true;
    rz.restore(); if (why.empty()) why = msg; if (first.empty() || attempt >= 15) break; tried.push_back(std::move(first)); }
  if (!why.empty()) rtWarn(l, "%s", why.c_str());
  return false;
}
static void eachVar(ClassObj* o, const RandRt* rc, const std::function<void(const RandVar&, const RandState*)>& fn) {   // rc: 맨 위 객체에만 준다
  if (rc && rc->checker) return; if (rc && rc->hasList) { for (auto& v : rc->list) fn(v, nullptr); return; }
  for (auto& v : randInfo(o->cls)->vars) fn(v, v.y->sig ? &gStatic : o->rs);
}
static void hook(FuncInfo* fn, ClassObj* o) {
  if (!fn) return; if (!fn->compiled && !fn->compiling) { gElab->compileFn(fn); if (diag.errors) rtFatal("compilation of '%s' failed", fn->name->c_str()); }
  if (!fn->code) return; Frame* c = newFrame(fn->fi, nullptr, o); callFunction(fn, c); release(c);
}
static void preObj(RCtx& cx, ClassObj* o, const RandRt* rc) {   // pre_randomize를 부르고, 켜져 있는 rand 객체 멤버로 내려간다 (18.6.2)
  if (!cx.seen.insert(o).second) return; cx.objs.push_back(Value::mkObj(o)); hook(randInfo(o->cls)->pre, o);
  vector<Value> kids;
  eachVar(o, rc, [&](const RandVar& v, const RandState* modes) { Loc L; varLoc(o, v, L); if (!L.v) return; string key = varKey(v.y);
    walk(*L.v, v.y->ty, false, modes, key, true, [&](Value& x, const Type* t, bool, const string&) { if (t->k == Type::Class && x.k == VK::Obj && x.o && x.o->otype == OT_CLASS) kids.push_back(x); }); });
  for (Value& k : kids) preObj(cx, (ClassObj*)k.o, nullptr);
}
// 순서 (18.6): pre_randomize → 켜져 있는 제약을 모아 푼다 → 값을 쓴다 → post_randomize. 풀리지 않으면 값은 그대로 두고 0을 돌려준다
static u64 randomizeObj(ClassObj* top, const RandRt& rc, Frame* f, SrcLoc l) {
  RCtx cx; cx.rng = &top->rng; preObj(cx, top, &rc);
  vector<SolveVar> sv; vector<ConsUse> uses;
  for (size_t i = 0; i < cx.objs.size(); i++) { ClassObj* o = (ClassObj*)cx.objs[i].o; for (auto& ci : o->cls->cons) if (consOn(o, ci)) if (ConsProg* p = classCons(ci.cls, ci.name)) uses.push_back({p, o, nullptr, (int)i}); }   // rank: soft의 우선순위는 담는 객체가 담긴 객체보다 높다 (18.5.14.1)
  if (rc.with) uses.push_back({rc.with, nullptr, f});
  if (!uses.empty()) {   // 난수 변수의 자리를 알려 주고 푼다. 아래에서 값을 쓸 때와 같은 순서로 돈다. 풀이기가 배열의 크기를 정하면(2) 배열을 맞추고 다시 한다
    Value keep; if (rc.self) { keep = rc.self->v; rc.self->v = Value::mkObj(top); }
    bool ok = solveAll(sv, uses, cx.rng, l, rc.checker, [&](const ArrLeaf* note) {
      for (Value& h : cx.objs) { ClassObj* o = (ClassObj*)h.o;
        eachVar(o, o == top ? &rc : nullptr, [&](const RandVar& v, const RandState* modes) {
          Loc L; varLoc(o, v, L); if (!L.v) return; string key = varKey(v.y);
          walk(*L.v, v.y->ty, v.randc, modes, key, true, [&](Value& x, const Type* t, bool randc, const string& k) { if (!t->bits()) return; SolveVar s; s.at = &x; s.w = t->w; s.ty = t; if (randc) s.cyc = &stateOf(o, v.y)->cyc[k]; sv.push_back(std::move(s)); }, note); }); } });
    if (rc.self) rc.self->v = keep;
    if (!ok) return 0; }
  size_t n = 0;
  for (Value& h : cx.objs) { ClassObj* o = (ClassObj*)h.o;
    eachVar(o, o == top ? &rc : nullptr, [&](const RandVar& v, const RandState* modes) {
      Loc L; varLoc(o, v, L); if (!L.v) return; Value nv = *L.v; string key = varKey(v.y); bool any = false;
      walk(nv, v.y->ty, v.randc, modes, key, true, [&](Value& x, const Type* t, bool randc, const string& k) {
        if (!t->bits()) return; size_t i = n++; any = true;
        RandCycle* cy = randc ? &stateOf(o, v.y)->cyc[k] : nullptr;
        if (i < sv.size() && sv[i].solved) { x = sv[i].out; if (cy) randcTake(*cy, t, x.a, sv[i].newCyc); } else x = randBits(cx, t, cy); });
      if (any) storeVal(L, std::move(nv)); }); }
  for (Value& h : cx.objs) hook(randInfo(((ClassObj*)h.o)->cls)->post, (ClassObj*)h.o);
  return 1;
}

Ex* Elab::lowerRandomize(BX* b) {
  auto* rc = (RandCall*)b->aux; SrcLoc l = b->loc; auto* e = new FnEx; Ex* ox = b->n != RK_SCOPE && !b->k.empty() && b->k[0]->ty->k == Type::Class ? lower(b->k[0]) : nullptr;
  auto arg = [&]() -> Ex* { return b->k.size() > (ox ? 1u : 0u) ? lower(b->k.back()) : nullptr; };
  switch (b->n) {
    case RK_OBJ: { auto* rt = new RandRt; rt->checker = rc->checker; rt->hasList = rc->hasList; for (Symbol* y : rc->list) rt->list.push_back(mkVar(y, rc->sc)); if (rc->prog) { rt->with = consAt(rc->prog, curFi); rt->self = rc->self; }
      e->fn = [=](Frame* f, Value& o) { Value h; ClassObj* c = objOf(ox, f, l, h); o = Value::mkInt(32, randomizeObj(c, *rt, f, l)); }; break; }
    case RK_SCOPE: { vector<std::pair<Lx*, const Type*>> tg; for (BX* k : b->k) tg.push_back({lowerL(k), k->ty}); ConsProg* wp = rc->prog ? consAt(rc->prog, curFi) : nullptr;   // 스레드의 난수를 쓴다 (18.12)
      e->fn = [=](Frame* f, Value& o) { RCtx cx; cx.rng = curRng(); vector<SolveVar> sv;
        if (wp) {   // with 절: 인자가 난수 변수다. 인자가 없으면 검사만 한다 (18.12.1)
          bool ok = solveAll(sv, {{wp, nullptr, f}}, cx.rng, l, tg.empty(), [&](const ArrLeaf* note) {
            for (auto& t : tg) { Loc L; t.first->loc(f, L); if (!L.v) continue; SolveVar s; s.at = L.v; s.lsb = L.lsb; s.w = L.w; s.ty = t.second; if (L.part) { sv.push_back(std::move(s)); continue; }
              string key; walk(*L.v, t.second, false, nullptr, key, true, [&](Value& x, const Type* ty, bool, const string&) { if (!ty->bits()) return; SolveVar q; q.at = &x; q.w = ty->w; q.ty = ty; sv.push_back(std::move(q)); }, note); } });
          if (!ok) { o = Value::mkInt(32, 0); return; } }
        size_t n = 0;
        for (auto& t : tg) { Loc L; t.first->loc(f, L); if (!L.v) continue; Value nv; loadVal(L, nv); string key; bool any = false;
          walk(nv, t.second, false, nullptr, key, true, [&](Value& x, const Type* ty, bool, const string&) { if (!ty->bits()) return; size_t i = n++; any = true; if (i < sv.size() && sv[i].solved) x = sv[i].out; else x = randBits(cx, ty, nullptr); });
          if (any) storeVal(L, std::move(nv)); }
        o = Value::mkInt(32, 1); }; break; }
    case RK_SRANDOM: { Ex* a = arg(); e->fn = [=](Frame* f, Value& o) { Value h; ClassObj* c = objOf(ox, f, l, h); c->rng = seedRng((u32)a->ev(f).a); o.clear(); }; break; }
    case RK_GETSTATE: e->fn = [=](Frame* f, Value& o) { Value h; ClassObj* c = objOf(ox, f, l, h); o = Value::mkStr(rngText(c->rng)); }; break;
    case RK_SETSTATE: { Ex* a = arg(); e->fn = [=](Frame* f, Value& o) { Value h; ClassObj* c = objOf(ox, f, l, h); Value v; u64 r; if (rngFrom(a->evp(f, v)->str(), r)) c->rng = r; else rtError(l, "set_randstate(): invalid state string"); o.clear(); }; break; }
    case RK_CMODE: { Ex* a = arg(); Atom cn = rc->cname;
      e->fn = [=](Frame* f, Value& o) { Value h; ClassObj* c = objOf(ox, f, l, h); bool on = a ? (a->ev(f).a & 1) != 0 : false; u64 cur = 1;
        for (auto& ci : c->cls->cons) if (!cn || ci.name == cn) { if (a) consSet(c, ci, on); else cur = consOn(c, ci); }
        if (a) o.clear(); else o = Value::mkInt(32, cur); }; break; }
    case RK_MODE: { Ex* a = arg(); Symbol* y = rc->var; vector<PathStep> ps;
      for (BX* q : rc->steps) { PathStep p; if (q->op == BO::Field) p.field = (int)q->n; else { p.at = q->k[0]->ty; if (p.at->k == Type::Assoc) { p.key = lower(q->k[1]); p.keySg = p.at->key && p.at->key->sg; } else p.idx = idxEv(q->k[1]); } ps.push_back(p); }
      e->fn = [=](Frame* f, Value& o) { Value h; ClassObj* c = ox ? objOf(ox, f, l, h) : nullptr; bool on = a ? (a->ev(f).a & 1) != 0 : false;
        if (!y) { for (auto& v : randInfo(c->cls)->vars) setMode(stateOf(c, v.y), varKey(v.y), on); o.clear(); return; }   // 객체의 모든 rand 변수
        string key = varKey(y); bool ok = pathKey(f, ps, key);
        if (a) { if (ok) setMode(stateOf(c, y), key, on); o.clear(); } else o = Value::mkInt(32, ok ? getMode(y->sig ? &gStatic : c->rs, key) : 0); }; break; }
    default: err(l, "internal: unknown randomize node"); throw CompileError{};
  }
  return e;
}
