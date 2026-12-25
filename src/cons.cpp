// 제약 풀이기 (IEEE 1800-2017 18.5, 18.7)
// 제약 블록은 컴파일할 때 BX로 바인딩해 두고(ConsProg), randomize()가 부르면 그때의 상태로 푼다.
//  - 난수 변수에 의존하지 않는 식은 시뮬레이터의 식 계산으로 값을 구해 상수로 쓴다(함수 호출, 실수, 문자열도 된다).
//  - 의존하는 식만 lower.cpp와 같은 폭·부호 규칙으로 비트 단위 논리식으로 펴서 SAT 풀이기(sat.cpp)에 넣는다.
//  - 난수 변수는 저장된 자리(Value*)로 알아본다. 좌변으로 내린 식(Lx)이 가리키는 자리가 난수 변수면 그 SAT 변수를 쓴다.
//  - 값은 변수마다 고른다: 형의 범위에서 고른 후보가 제약에 맞는지 SAT으로 묻고, 안 맞으면 가능한 최소·최대 사이에서 다시 고른다.
#include "cons.h"
#include "sat.h"
using namespace ast;

struct CItem { ConsItem::K k; SrcLoc loc; BX* e = nullptr; vector<CItem*> a, b; };
struct ConsProg { vector<CItem*> items; FrameInfo* fi = nullptr; std::map<std::tuple<BX*, u32, int>, Ex*> ex; std::unordered_map<BX*, Lx*> lx; };   // ex, lx: 처음 쓸 때 내린 식

// ---------------------------------------------------------------- 바인딩
static bool hasCaseEq(const Expr* e) {   // 함수 인자 밖에 쓴 ===, !==
  if (!e || e->k == EK::Call || e->k == EK::SysCall) return false; if (e->k == EK::Binary && (e->op == T::CaseEq || e->op == T::CaseNe)) return true;
  for (const Expr* k : e->a) if (hasCaseEq(k)) return true; return false;
}
static bool randSize(const BX* b) {   // rand로 선언한 동적 배열·큐의 size()
  if (!b) return false;
  if (b->op == BO::Method && b->name && *b->name == "size" && !b->k.empty() && (b->k[0]->ty->k == Type::Dyn || b->k[0]->ty->k == Type::Queue)) {
    const BX* r = b->k[0]; while (r->op == BO::Elem || r->op == BO::Field) r = r->k[0]; if (r->sym && r->sym->vd && (r->sym->vd->rand || r->sym->vd->randc)) return true; }
  for (const BX* k : b->k) if (randSize(k)) return true; return false;
}
static BX* consExpr(Elab* E, Expr* e, Scope* s) {
  if (e->k == EK::Dist) {   // 가중치는 아직 쓰지 않는다: 목록에 있는 값만 고른다
    warnAt(e->loc, "the weights of 'dist' are not supported yet; the values are chosen as with 'inside'");
    Expr* in = new Expr; in->k = EK::Inside; in->loc = e->loc; in->a.push_back(e->a[0]); for (size_t i = 1; i < e->a.size(); i++) if (e->a[i]->a[0]->k != EK::Default) in->a.push_back(e->a[i]->a[0]); e = in; }
  if (hasCaseEq(e)) { E->err(e->loc, "'===' and '!==' cannot be used in a constraint"); throw CompileError{}; }   // 18.3
  return E->toBool(E->bind(e, s));
}
static void bindItems(Elab* E, const vector<ConsItem*>& in, Scope* s, vector<CItem*>& out) {
  for (ConsItem* c : in) {
    const char* skip = nullptr;
    switch (c->k) {
      case ConsItem::Block: bindItems(E, c->a, s, out); continue;
      case ConsItem::Foreach: skip = "'foreach' in a constraint"; break;
      case ConsItem::Unique: skip = "'unique' in a constraint"; break;
      case ConsItem::DisableSoft: skip = "'disable soft'"; break;
      case ConsItem::Solve: warnAt(c->loc, "'solve ... before' is not supported yet and is ignored (it only changes the distribution of the values)"); continue;
      default: if (c->soft) skip = "a 'soft' constraint"; break; }
    if (skip) { warnAt(c->loc, "%s is not supported yet and is ignored by randomize()", skip); continue; }
    auto* it = new CItem; it->k = c->k; it->loc = c->loc; it->e = consExpr(E, c->e, s);
    if (randSize(it->e)) { warnAt(c->loc, "a constraint on the size() of a random array is not supported yet and is ignored by randomize()"); continue; }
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
  self = new Signal; self->ty = c->ty; self->v = Value::mkObj(nullptr);
  Scope* w = new Scope; w->ref = 1; w->otype = OT_SCOPE; w->k = Scope::Block; w->lex = s; w->mod = s->mod; w->parent = s; w->unitExp = s->unitExp; w->precExp = s->precExp;
  Symbol* y = new Symbol; y->k = Symbol::Var; y->name = aSelf; y->state = 2; y->sc = w; y->ty = c->ty; y->sig = self; BX* a = mk(BO::Sig, c->ty, l); a->sig = self; a->sym = y; y->alias = a; w->syms[aSelf] = y;
  WithRw rw{this, c, ids, aSelf}; for (ConsItem*& ci : items) ci = rw.item(ci);
  return bindCons(items, w);
}

// ---------------------------------------------------------------- 비트 단위 식
namespace {
typedef int Lit; const Lit LT = Sat::True, LF = Sat::False;
struct BV { vector<Lit> b; Lit x = LF; };   // b[0]이 LSB. x: 값에 x나 z가 있다(이 값을 쓴 제약은 성립하지 않는다)
struct B3 { Lit t, f; };                    // 분명히 참, 분명히 거짓. 둘 다 아니면 x
struct Unsup { SrcLoc loc; const char* what; };   // 아직 풀지 못하는 식
struct SoftNull { bool sv = gSoft; SoftNull() { gSoft = true; } ~SoftNull() { gSoft = sv; } };   // null 접근을 예외로 받는다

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

struct CS {
  Work* wk; Sat& sat; Gates& gh; vector<SolveVar>& vars; u64* rng; std::unordered_map<const Value*, vector<int>> at; std::unordered_map<const Value*, bool> aggHas;
  ConsProg* p = nullptr; Frame* f = nullptr; bool sawX = false;
  static Work* take() { if (gWork.empty()) return new Work; Work* w = gWork.back(); gWork.pop_back(); return w; }
  CS(vector<SolveVar>& v, u64* r) : wk(take()), sat(wk->sat), gh(wk->gh), vars(v), rng(r) { sat.reset(seed(r)); gh.clear(); for (size_t i = 0; i < v.size(); i++) at[v[i].at].push_back((int)i); }
  ~CS() { gWork.push_back(wk); }
  static u64 seed(u64* r) { u64 h = rngNext(r); return h << 32 | rngNext(r); }
  u64 rnd64() { return seed(rng); }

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
  Lit Mux(Lit s, Lit t, Lit e) { if (s == LT || t == e) return t; if (s == LF) return e; return Or(And(s, t), And(s ^ 1, e)); }
  typedef vector<Lit> Vec;
  Vec muxv(Lit s, const Vec& t, const Vec& e) { Vec r(t.size()); for (size_t i = 0; i < r.size(); i++) r[i] = Mux(s, t[i], e[i]); return r; }
  Vec addv(const Vec& a, const Vec& b, Lit c) { Vec s(a.size()); for (size_t i = 0; i < a.size(); i++) { Lit x = Xor(a[i], b[i]); s[i] = Xor(x, c); c = Or(And(a[i], b[i]), And(x, c)); } return s; }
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
  Lit ltv(const Vec& a, const Vec& b, bool sg) {   // a < b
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
      q[i] = c; for (size_t j = 0; j < D; j++) r[j] = Mux(c, s[j], t[j]); } }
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
  Vec& bitsOf(SolveVar& v) {   // 처음 쓰일 때 SAT 변수를 만든다. enum은 이름 있는 값만 갖는다 (18.4)
    if (!v.bits.empty()) return v.bits; v.bits.resize(v.w); for (Lit& l : v.bits) l = sat.newVar();
    if (v.ty->k == Type::Enum && !v.ty->en.empty()) { Vec any; for (auto& m : v.ty->en) any.push_back(eqv(v.bits, konst(m.v, v.w, false).b)); sat.addClause(any); }
    return v.bits; }

  // ---- 상태 식: 시뮬레이터의 식 계산을 쓴다
  Ex* exOf(BX* b, u32 W, int mode) {   // mode 0/1: lowerCtx(W, 부호), 2: lowerBool, 3: lower
    auto key = std::make_tuple(b, W, mode); auto it = p->ex.find(key); if (it != p->ex.end()) return it->second;
    FrameInfo* sv = gElab->curFi; gElab->curFi = p->fi; Ex* e = nullptr;
    try { e = mode == 2 ? gElab->lowerBool(b) : mode == 3 ? gElab->lower(b) : gElab->lowerCtx(b, W, mode == 1); } catch (CompileError&) { e = nullptr; }
    gElab->curFi = sv; if (!e) rtFatal("compilation of a constraint failed"); return p->ex[key] = e; }
  bool locOf(BX* b, Loc& L) {   // b가 가리키는 자리. null 객체를 거치면 false
    Lx*& lx = p->lx[b];
    if (!lx) { FrameInfo* sv = gElab->curFi; gElab->curFi = p->fi; try { lx = gElab->lowerL(b); } catch (CompileError&) { lx = nullptr; } gElab->curFi = sv; if (!lx) rtFatal("compilation of a constraint failed"); }
    SoftNull soft; try { lx->loc(f, L); } catch (NullSoft&) { return false; } return true; }
  bool holds(const Value* v) {   // 이 값(집합체면 그 안)에 난수 변수가 있는가
    if (at.count(v)) return true; if (v->k != VK::Agg) return false; auto it = aggHas.find(v); if (it != aggHas.end()) return it->second;
    bool r = false; Agg* g = v->g; if (g->k == Agg::Assoc) { for (auto& e : *g->m) if ((r = holds(&e.second))) break; } else for (size_t i = 0; i < g->size() && !r; i++) r = holds(&g->at(i));
    return aggHas[v] = r; }
  bool holdsLoc(const Loc& L) {
    auto it = at.find(L.v); if (it == at.end()) return holds(L.v);
    for (int i : it->second) { const SolveVar& v = vars[(size_t)i]; if (!L.part || (L.lsb < v.lsb + (i64)v.w && v.lsb < L.lsb + (i64)L.w)) return true; } return false; }
  bool hasRand(BX* b) {   // b의 값이 난수 변수에 달려 있는가
    if (!b || b->isConst) return false;
    switch (b->op) {
      case BO::Const: case BO::Unbased: case BO::Null: case BO::This: case BO::TypeR: case BO::ScopeR: case BO::ModR: return false;
      case BO::Sig: case BO::Local: { if (b->op == BO::Sig && (!b->sig || (b->sym && b->sym->k == Symbol::Param))) return false; Loc L; return locOf(b, L) && L.v && holdsLoc(L); }
      case BO::Prop: {
        if (hasRand(b->k[0])) return true; Value t; const Value* h = nullptr; { SoftNull soft; try { h = exOf(b->k[0], 0, 3)->evp(f, t); } catch (NullSoft&) { return false; } }
        if (h->k != VK::Obj || !h->o || h->o->otype != OT_CLASS || (size_t)b->n >= ((ClassObj*)h->o)->p.size()) return false; return holds(&((ClassObj*)h->o)->p[(size_t)b->n]); }
      case BO::Elem: case BO::Field: case BO::Sel: case BO::Slice: {
        for (size_t i = 1; i < b->k.size(); i++) if (hasRand(b->k[i])) return true;
        if (!hasRand(b->k[0])) return false; if (!gElab->isLv(b)) return true; Loc L; return locOf(b, L) && L.v && holdsLoc(L); }
      default: break; }
    for (BX* k : b->k) if (hasRand(k)) return true;
    if (b->op == BO::Method && b->aux) return hasRand(((WithInfo*)b->aux)->e); if (b->op == BO::Agg && b->aux) return hasRand((BX*)b->aux);
    return false; }

  // ---- 난수 변수에 의존하는 식. ctx, self는 lower.cpp의 lowerCtx, lowerSelf와 같은 규칙이다
  BV any(BX* b) { if (!b->ty->bits()) throw Unsup{b->loc, "a value that is not integral"}; return ctx(b, b->ty->w, b->ty->sg); }
  BV ref(BX* b) {   // 변수(의 원소, 멤버, 비트 선택)
    for (BX* q = b; q->op == BO::Elem || q->op == BO::Field || q->op == BO::Sel || q->op == BO::Slice; q = q->k[0]) for (size_t i = 1; i < q->k.size(); i++) if (hasRand(q->k[i])) throw Unsup{q->loc, "an index"};
    if (!b->ty->bits()) throw Unsup{b->loc, "a value that is not integral"};
    u32 w = b->ty->w; BV r; r.b.assign(w, LF); Loc L; if (!locOf(b, L) || !L.v || L.v->k != VK::Int) { r.x = LT; sawX = true; return r; }
    const Value& sv = *L.v; const u64* q = sv.words(); auto it = at.find(L.v); i64 base = L.part ? L.lsb : 0;
    for (u32 i = 0; i < w; i++) {
      i64 pos = base + i; SolveVar* rv = nullptr; if (it != at.end()) for (int k : it->second) { SolveVar& v = vars[(size_t)k]; if (pos >= v.lsb && pos < v.lsb + (i64)v.w) rv = &v; }
      if (rv) { r.b[i] = bitsOf(*rv)[(size_t)(pos - rv->lsb)]; continue; }
      if (pos < 0 || pos >= (i64)sv.w) { r.x = LT; sawX = true; continue; }
      V2 bit = wv::bit(q, sv.w, (u32)pos); if (bit.b) { r.x = LT; sawX = true; } else if (bit.a) r.b[i] = LT; }
    return r; }
  BV ctx(BX* b, u32 W, bool S) {
    if (b->op == BO::Unbased) { BV r; r.b.assign(W, b->n == 1 ? LT : LF); if (b->n > 1) { r.x = LT; sawX = true; } return r; }
    if (!hasRand(b)) { Value v; exOf(b, W, S)->evv(f, v); return konst(v, W, false); }
    if (b->op == BO::Bin && b->k[0]->ty->bits() && b->k[1]->ty->bits()) {
      BX *l = b->k[0], *r = b->k[1];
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
          if (hasRand(r)) throw Unsup{b->loc, "'**' with an exponent"}; Value ev; exOf(r, 0, 3)->evv(f, ev); BV x = ctx(l, W, S), o; o.x = x.x; if (ev.k != VK::Int || ev.hasX()) { o.b.assign(W, LF); o.x = LT; sawX = true; return o; }
          if (r->ty->sg && ev.toI64(true) < 0) throw Unsup{b->loc, "'**' with a negative exponent"};
          u64 e = ev.words()[0]; Vec res(W, LF), base = x.b; res[0] = LT; while (e) { if (e & 1) res = mulv(res, base); e >>= 1; if (e) base = mulv(base, base); } o.b = res; return o; }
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
          Value v; exOf(r, cw, cs)->evv(f, v); if (v.k != VK::Int) throw Unsup{b->loc, "a comparison of values that are not integral"}; const u64* q = v.words(); u32 n = nW(v.w); o = LT;
          for (u32 i = 0; i < cw && i < v.w; i++) { if (q[n + i / 64] >> (i % 64) & 1) continue; o = And(o, x.b[i] ^ (q[i / 64] >> (i % 64) & 1 ? 0 : 1)); }
          BV res; res.b = {op == T::WildEq ? o : o ^ 1}; res.x = x.x; return res; }
        y = ctx(r, cw, cs);
        switch (op) {
          case T::EqEq: case T::CaseEq: case T::WildEq: o = eqv(x.b, y.b); break; case T::NotEq: case T::CaseNe: case T::WildNe: o = eqv(x.b, y.b) ^ 1; break;
          case T::Lt: o = ltv(x.b, y.b, cs); break; case T::Ge: o = ltv(x.b, y.b, cs) ^ 1; break; case T::Gt: o = ltv(y.b, x.b, cs); break; case T::Le: o = ltv(y.b, x.b, cs) ^ 1; break;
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
        if (av.g->k == Agg::Assoc) { for (auto& e : *av.g->m) one(e.second); } else for (size_t i = 0; i < av.g->size(); i++) one(av.g->at(i));
        res.b = {o}; res.x = xv.x; return res; }
      case BO::Sig: case BO::Local: case BO::Prop: case BO::Elem: case BO::Field: return ref(b);
      case BO::Sys: {
        const string& n = b->name ? *b->name : string(); bool ones = n == "$countones", hot = n == "$onehot", hot0 = n == "$onehot0";
        if ((ones || hot || hot0) && b->k.size() == 1 && b->k[0]->ty->bits()) {
          BV a = any(b->k[0]), res; res.x = a.x; Vec cnt(32, LF); for (Lit l : a.b) { if (l == LF) continue; Vec one(32, LF); one[0] = l; cnt = addv(cnt, one, LF); }
          if (ones) { res.b = cnt; res.b.resize(w, LF); return res; }
          Lit hi = LF; for (size_t i = 1; i < cnt.size(); i++) hi = Or(hi, cnt[i]); res.b = {hot ? And(cnt[0], hi ^ 1) : hi ^ 1}; return res; }
        throw Unsup{b->loc, "this system function with an argument"}; }
      case BO::Call: throw Unsup{b->loc, "a function call with an argument"};
      case BO::Method: throw Unsup{b->loc, "this method call on a value"};
      default: throw Unsup{b->loc, "this expression"};
    }
  }
  B3 cond(BX* b) {   // lowerBool. 왼쪽이 정해지면 오른쪽은 보지 않는다(18.5.13의 guard)
    if (!hasRand(b)) { V2 v = exOf(b, 0, 2)->ev(f); if (v.b & 1) { sawX = true; return {LF, LF}; } return v.a & 1 ? B3{LT, LF} : B3{LF, LT}; }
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
  std::set<std::pair<u32, u32>>& told() { static std::set<std::pair<u32, u32>> s; return s; }
  Lit skip(const Unsup& u) { if (told().insert({u.loc.file, u.loc.line}).second) rtWarn(u.loc, "%s that depends on a random variable is not supported in a constraint yet; the constraint is ignored", u.what); return LT; }
  Lit all(const vector<CItem*>& v) { Lit r = LT; for (CItem* it : v) r = And(r, item(it)); return r; }
  Lit item(CItem* it) {
    try {
      B3 g = cond(it->e); if (it->k == ConsItem::ExprC) return g.t;
      Lit a = g.f == LT ? LT : all(it->a); if (it->k != ConsItem::IfElse) return Or(g.f, a);   // e -> {a}
      Lit e = g.t == LT ? LT : all(it->b); return And(Or(g.f, a), Or(g.t, e));                  // if (e) {a} else {b}
    } catch (Unsup& u) { return skip(u); }
  }

  // ---- 값 고르기
  static bool bitOf(const Value& c, u32 i) { return c.words()[i / 64] >> (i % 64) & 1; }
  static void setBit(Value& c, u32 i) { c.words()[i / 64] |= 1ull << (i % 64); }
  Value valOf(const SolveVar& v) { Value c = Value::mkInt(v.w, 0); for (u32 i = 0; i < v.w; i++) if (sat.val(v.bits[i])) setBit(c, i); return c; }   // 마지막으로 풀린 답에서의 값
  // 변수마다 그 변수가 든 묶음(scope)만 푼다. 다른 묶음의 변수와는 제약으로 이어져 있지 않다
  std::unordered_map<int, vector<int>> scopes;
  // 값을 고르는 중의 풀이는 오래 끌지 않는다. 변수 하나에 쓰는 conflict가 한도(stop)를 넘으면 hard: 더 뽑아 보지 않고 풀이기가 찾은 답을 쓴다
  bool hard = false; u64 stop = 0;
  int quick(const vector<int>& as, const vector<int>& scope) {
    if (sat.conflicts >= stop) { hard = true; return -1; }
    u64 lim = sat.limit; sat.limit = stop - sat.conflicts; int r = sat.solve(as, scope); sat.limit = lim; if (r < 0) hard = true; return r; }
  int tryVal(const SolveVar& v, const Value& c, const vector<int>& scope) {   // v == c로 풀리는가
    vector<int> as; for (u32 i = 0; i < v.w; i++) { Lit l = v.bits[i]; bool want = bitOf(c, i); int fx = sat.fixed(l); if (fx >= 0) { if ((fx != 0) != want) return 0; continue; } as.push_back(want ? l : l ^ 1); }
    return quick(as, scope); }
  Value bound(const SolveVar& v, bool mx, const vector<int>& scope) {   // 지금 가질 수 있는 가장 큰(작은) 값. 끝나면 마지막 답이 그 값이다
    Value c = Value::mkInt(v.w, 0); vector<int> as; bool sg = v.ty->sg;
    for (u32 i = v.w; i-- > 0;) {
      Lit l = v.bits[i]; bool want = mx != (sg && i + 1 == v.w), got; int fx = sat.fixed(l);
      if (fx >= 0) got = fx != 0;
      else if (hard) got = sat.val(l);
      else { as.push_back(want ? l : l ^ 1); got = want; if (sat.val(l) != want && quick(as, scope) != 1) { as.back() ^= 1; got = !want; } }   // 풀리지 않으면(한도를 넘겨도) 지난 답이 반대쪽의 증인이다
      if (got) setBit(c, i); }
    return c; }
  void fix(SolveVar& v, const Value& c) { for (u32 i = 0; i < v.w; i++) sat.add({bitOf(c, i) ? v.bits[i] : v.bits[i] ^ 1}); v.out = c; v.solved = true; }
  Value cand(const SolveVar& v) {   // 제약이 없을 때 고를 값
    if (v.ty->k == Type::Enum && !v.ty->en.empty()) return v.ty->en[rnd64() % v.ty->en.size()].v;
    Value c = Value::mkInt(v.w, 0); u64* q = c.words(); u32 n = nW(v.w); for (u32 i = 0; i < n; i++) q[i] = rnd64(); q[n - 1] &= topMask(v.w); return c; }
  void pick(SolveVar& v) {
    const vector<int>& scope = scopes[sat.group(v.bits[0])];
    const u64 budget = 500;
    hard = false; stop = sat.conflicts + budget;
    for (int t = 0; t < 3 && !hard; t++) { Value c = cand(v); if (tryVal(v, c, scope) == 1) { fix(v, c); return; } }
    Value lo = bound(v, false, scope), hi = bound(v, true, scope); bool same = true; for (u32 i = 0; i < v.w && same; i++) same = bitOf(lo, i) == bitOf(hi, i);
    for (int t = 0; t < 24 && !same && !hard; t++) {   // [lo, hi]에서 고른다. 64비트가 넘으면 lo와 hi가 같은 윗부분만 맞춘다
      Value c = Value::mkInt(v.w, 0);
      if (v.w <= 64) { u64 bias = v.ty->sg ? 1ull << (v.w - 1) : 0, a = lo.a ^ bias, z = hi.a ^ bias, span = z - a + 1, r = rnd64(); c.a = ((span ? a + r % span : r) ^ bias) & maskW(v.w); }
      else { bool diff = false; for (u32 i = v.w; i-- > 0;) { diff = diff || bitOf(lo, i) != bitOf(hi, i); if (diff ? rnd64() & 1 : bitOf(lo, i)) setBit(c, i); } }
      if (tryVal(v, c, scope) == 1) { fix(v, c); return; } }
    if (!same || hard) { sat.shuffle(scope); stop = sat.conflicts + budget; quick({}, scope); }   // 그래도 없으면 풀이기가 찾은 답을 쓴다(실패하면 지난 답이 그대로 남아 있다)
    fix(v, valOf(v)); }
  int sample() {
    vector<SolveVar*> order; for (SolveVar& v : vars) if (!v.bits.empty()) { order.push_back(&v); for (u32 i = 1; i < v.w; i++) sat.link(v.bits[0], v.bits[i]); }
    for (size_t x = 1; x < sat.vars(); x++) scopes[sat.group(2 * (int)x)].push_back((int)x);
    for (auto& s : scopes) if (s.second.size() > 1) { sat.shuffle(s.second); int r = sat.solve({}, s.second); if (r != 1) return r; }
    for (size_t i = order.size(); i > 1; i--) std::swap(order[i - 1], order[rnd64() % i]);
    std::stable_sort(order.begin(), order.end(), [](const SolveVar* a, const SolveVar* b) { return a->w > b->w; });   // 값이 많은 변수부터 정한다
    for (SolveVar* v : order) pick(*v);
    return sat.ok ? 1 : 0; }
};
}

int solveCons(vector<SolveVar>& vars, const vector<ConsUse>& uses, u64* rng, SrcLoc at, bool quiet) {
  CS s(vars, rng); const CItem* bad = nullptr;
  for (const ConsUse& u : uses) {
    Frame* f = u.f ? u.f : newFrame(u.p->fi, nullptr, u.self); s.p = u.p; s.f = f;
    for (CItem* it : u.p->items) { Lit l = s.item(it); if (l == LF && !bad) bad = it; s.sat.add({l}); }
    if (!u.f) release(f); }
  int r = bad || !s.sat.ok ? 0 : s.sample();
  if (r == 1) return 1;
  for (SolveVar& v : vars) v.solved = false;
  if (r < 0) rtWarn(at, "randomize() failed: the constraint solver gave up (the constraints are too hard)");
  else if (!quiet) { if (bad) rtWarn(at, "randomize() failed: the constraint at %s cannot be satisfied%s", locStr(bad->loc).c_str(), s.sawX ? " (an expression has x or z bits)" : ""); else rtWarn(at, "randomize() failed: the constraints cannot be satisfied together"); }
  return 0;
}
