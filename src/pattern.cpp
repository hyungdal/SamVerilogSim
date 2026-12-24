// union의 저장과 읽기(7.3), tagged 식(11.9), 패턴 매칭(12.6)
// unpacked union은 멤버마다 칸이 있고 마지막 칸에 "지금 값을 가진 멤버의 번호"를 둔다. tagged이면 그 번호가 태그다.
#include "sys.h"
using namespace ast;

// ---------------------------------------------------------------- 값
static bool isSeq(const Type* t) { return (t->k == Type::Struct && !t->isUnion) || t->k == Type::Fixed; }
static const Type* partTy(const Type* t, size_t i) { return t->k == Type::Fixed ? t->el : t->f[i].ty; }
static void overlay(const Value& s, const Type* a, const Type* b, Value& o) {   // a로 쓴 값을 b로 읽는다. 정수는 LSB를 맞추고, 묶음은 앞에서부터 짝을 맞춘다
  if (a == b) { o = s; return; }
  if (a->bits() && b->bits()) { u64* d = WTMP(b->w); wv::resize(d, b->w, s.words(), s.w, false); if (!b->four) toTwo(d, b->w); o = Value::mkWide(b->w, d); return; }
  if (isSeq(a) && isSeq(b)) { o = defVal(b); size_t n = std::min(s.g->v.size(), o.g->v.size()); for (size_t i = 0; i < n; i++) { Value t; overlay(s.g->v[i], partTy(a, i), partTy(b, i), t); o.g->v[i] = std::move(t); } return; }
  if (isSeq(a) && s.g->v.size()) { overlay(s.g->v[0], partTy(a, 0), b, o); return; }
  if (isSeq(b)) { o = defVal(b); if (o.g->v.size()) { Value t; overlay(s, a, partTy(b, 0), t); o.g->v[0] = std::move(t); } return; }
  if (a->isReal() && b->bits()) { overlay(Value::mkInt(64, s.a), tyLongint, b, o); return; }
  if (a->bits() && b->isReal()) { Value t; overlay(s, a, tyLongint, t); double d; memcpy(&d, &t.a, 8); o = Value::mkReal(d); return; }
  if (a->isReal() && b->isReal()) { o = s; return; }
  if (tyEquiv(a, b)) o = s; else o = defVal(b);
}
void unionRead(const Agg* g, u32 n, Value& o) { u32 c = (u32)g->v.back().a; overlay(g->v[c], g->ut->f[c].ty, g->ut->f[n].ty, o); }
Value unionVal(const Type* t, u32 n, Value&& v) { Value r = defVal(t); r.g->v[n] = std::move(v); r.g->v.back().a = n; return r; }
static void tagErr(SrcLoc l, const Type* t, u32 want, const string& now) { if (!gSoft) rtError(l, "member '%s' of a tagged union is accessed while the tag is %s", t->f[want].name->c_str(), now.c_str()); }

struct TaggedEx : ValEx { const Type* t; u32 n; Ex* e; TaggedEx(const Type* a, u32 b, Ex* c) : t(a), n(b), e(c) {} void evv(Frame* f, Value& o) override { Value v; if (e) e->evv(f, v); o = unionVal(t, n, std::move(v)); } };
struct UFieldEx : PlaceEx {
  Ex* a; u32 n; const Type* t; SrcLoc loc; Value dv; UFieldEx(Ex* e, u32 i, const Type* ty, SrcLoc l) : a(e), n(i), t(ty), loc(l), dv(defVal(ty->f[i].ty)) {}
  const Value* evp(Frame* f, Value& o) override {
    const Agg* g; Value q; const Value* p = a->evp(f, q); g = p->g; u32 c = (u32)g->v.back().a; if (c == n) { if (p == &q) { o = g->v[n]; return &o; } return &g->v[n]; }
    if (t->tagged) { tagErr(loc, t, n, "'" + *t->f[c].name + "'"); return &dv; } Value r; unionRead(g, n, r); o = std::move(r); return &o; }
};
struct UFieldLx : Lx {
  Lx* b; u32 n; const Type* t; SrcLoc at; UFieldLx(Lx* x, u32 i, const Type* ty, SrcLoc l) : b(x), n(i), t(ty), at(l) {}
  void loc(Frame* f, Loc& o) override {
    b->loc(f, o); if (!o.v) return; Agg* g = o.v->g; u32 c = (u32)g->v.back().a;
    if (c != n) { if (t->tagged) { tagErr(at, t, n, "'" + *t->f[c].name + "'"); o.v = nullptr; return; } Value v; unionRead(g, n, v); g->v[n] = std::move(v); }   // 일부만 쓸 때를 위해 지금 값을 옮겨 둔다
    if (!t->tagged) { o.utag = &g->v.back(); o.un = n; } o.leaf += t->f[n].off; o.v = &g->v[n]; o.w = t->f[n].ty->w; }
};
struct TagCk {   // packed tagged union의 태그 검사
  Ex* tag; u32 n; const Type* t; SrcLoc loc;
  bool ok(Frame* f) { V2 v = tag->ev(f); if (!v.b && v.a == n) return true; tagErr(loc, t, n, v.b ? "unknown" : v.a < t->f.size() ? "'" + *t->f[v.a].name + "'" : std::to_string(v.a)); return false; }
};
struct TagCkEx : Ex { Ex* e; TagCk c; TagCkEx(Ex* x, TagCk k) : e(x), c(k) { w = x->w; } V2 ev(Frame* f) override { if (w > 64) { u64* t = WTMP(w); evw(f, t); return {t[0], t[nW(w)]}; } if (c.ok(f)) return e->ev(f); u64 m = two ? 0 : maskW(w); return {m, m}; } void evw(Frame* f, u64* d) override { if (c.ok(f)) e->evw(f, d); else if (two) wv::zero(d, w); else wv::allX(d, w); } };
struct TagCkLx : Lx { Lx* b; TagCk c; TagCkLx(Lx* x, TagCk k) : b(x), c(k) {} void loc(Frame* f, Loc& o) override { if (c.ok(f)) b->loc(f, o); else o.v = nullptr; } };
struct CaseMatchEx : Ex {   // casez, casex의 비교. 양쪽의 z(와 x)를 무시한다 (12.5.1)
  Ex *x, *y; u32 cw; bool cx; CaseMatchEx(Ex* a, Ex* b, u32 n, bool c) : x(a), y(b), cw(n), cx(c) { w = 1; two = true; }
  V2 ev(Frame* f) override { u64 *p = WTMP(cw), *q = WTMP(cw); x->evw(f, p); y->evw(f, q); u32 n = nW(cw); for (u32 i = 0; i < n; i++) { u64 dc = cx ? p[n + i] | q[n + i] : (p[n + i] & ~p[i]) | (q[n + i] & ~q[i]); if (((p[i] ^ q[i]) | (p[n + i] ^ q[n + i])) & ~dc) return {0, 0}; } return {1, 0}; }
};
struct HoldSetEx : Ex { Ex* e; HoldEx* h; HoldSetEx(Ex* a, HoldEx* b) : e(a), h(b) { w = 1; two = true; } V2 ev(Frame* f) override { Value v; e->evv(f, v); h->v = std::move(v); return {1, 0}; } };

static u32 tagW(const Type* t) { return t->w - (u32)t->l; }   // packed tagged union: l이 태그의 시작
static TagCk mkCk(Elab* E, BX* b) { const Type* t = b->k[0]->ty; return {E->lower(E->partSel(b->k[0], t->l, tagW(t), b->loc)), (u32)b->n2 - 1, t, b->loc}; }
Ex* Elab::tagCheck(BX* b, Ex* e) { bool two = e->two; auto* r = new TagCkEx(e, mkCk(this, b)); r->w = b->sw; r->two = two; return r; }
Lx* Elab::tagCheckL(BX* b, Lx* x) { return new TagCkLx(x, mkCk(this, b)); }
Ex* Elab::unionField(BX* b) { return new UFieldEx(lower(b->k[0]), (u32)b->n, b->k[0]->ty, b->loc); }
Lx* Elab::unionFieldL(BX* b) { return new UFieldLx(lowerL(b->k[0]), (u32)b->n, b->k[0]->ty, b->loc); }
Ex* Elab::lowerMatch(BX* b) {
  if (b->op == BO::TaggedE) return new TaggedEx(b->ty, (u32)b->n, b->k.empty() ? nullptr : lower(b->k[0]));
  if (b->aux) return new HoldSetEx(lower(b->k[0]), (HoldEx*)b->aux);
  BX *x = b->k[0], *y = b->k[1]; u32 cw = std::max(x->ty->w, y->ty->w); bool sg = x->ty->sg && y->ty->sg; return new CaseMatchEx(lowerCtx(x, cw, sg), lowerCtx(y, cw, sg), cw, b->t == T::kw_casex);
}

// ---------------------------------------------------------------- tagged 식
BX* Elab::bindTagged(Expr* e, Scope* s, Type* t) {
  SrcLoc l = e->loc; if (!t || !t->tagged) { err(l, "tagged expression needs a tagged union type"); throw CompileError{}; }
  size_t i = 0; while (i < t->f.size() && t->f[i].name != e->name) i++; if (i == t->f.size()) { err(l, "union has no member '%s'", e->name->c_str()); throw CompileError{}; }
  Type* ft = t->f[i].ty; BX* v = nullptr; bool vd = ft->k == Type::Void;
  if (e->a.empty() != vd) { err(l, vd ? "void member '%s' takes no value" : "tagged member '%s' needs a value", e->name->c_str()); throw CompileError{}; } if (!vd) v = assignConv(bind(e->a[0], s, ft), ft, l);
  if (t->k == Type::Struct) { BX* b = mk(BO::TaggedE, t, l); b->n = (i64)i; if (v) b->k = {v}; else if (vd) { b->cv = unionVal(t, (u32)i, Value()); b->isConst = true; return b; } return fold(b); }
  vector<BX*> k; u32 tw = tagW(t), fw = vd ? 0 : ft->w; if (tw) k.push_back(mkConst(Value::mkInt(tw, i), tyBits(tw, false, false), l)); if (t->l > fw) k.push_back(mkConst(Value::mkInt((u32)t->l - fw, 0), tyBits((u32)t->l - fw, false, false), l)); if (v) k.push_back(v);
  return fold(mk(BO::Concat, t, l, k));
}

// ---------------------------------------------------------------- 패턴
bool hasMatch(const Expr* e) { return e && (e->k == EK::Matches || (e->k == EK::Binary && e->op == T::AndAndAnd && (hasMatch(e->a[0]) || hasMatch(e->a[1])))); }
static void clauses(Expr* e, vector<Expr*>& o) { if (e->k == EK::Binary && e->op == T::AndAndAnd) { clauses(e->a[0], o); clauses(e->a[1], o); } else o.push_back(e); }
BX* Elab::patCond(Expr* p, BX* v, Scope* s, T kind, vector<std::pair<Expr*, BX*>>& vars) {   // v가 p와 맞는 조건. 항상 맞으면 null
  SrcLoc l = p->loc; Type* t = v->ty; auto both = [&](BX* a, BX* b) { return !a ? b : !b ? a : binop(T::AndAnd, a, b, l); };
  switch (p->k) {
    case EK::Star: return nullptr;
    case EK::Empty: for (auto& q : vars) if (q.first->name == p->name) err(l, "pattern variable '%s' is already declared (%s)", p->name->c_str(), locStr(q.first->loc).c_str()); vars.push_back({p, v}); return nullptr;
    case EK::Tagged: {
      if (!t->tagged) { err(l, "a tagged pattern needs a tagged union but the value has type %s", tyName(t).c_str()); throw CompileError{}; }
      size_t i = 0; while (i < t->f.size() && t->f[i].name != p->name) i++; if (i == t->f.size()) { err(l, "union has no member '%s'", p->name->c_str()); throw CompileError{}; }
      Type* ft = t->f[i].ty; BX *tag, *in = nullptr; if (t->k == Type::Struct) { tag = mk(BO::Field, tyInt, l, {v}); tag->n = (i64)t->f.size(); tag->flag = true; if (ft->k != Type::Void) { in = mk(BO::Field, ft, l, {v}); in->n = (i64)i; in->flag = true; } } else { tag = tagW(t) ? partSel(v, t->l, tagW(t), l) : nullptr; if (ft->k != Type::Void) in = partSel(v, 0, ft->w, l, ft); }
      if (!p->a.empty() && !in) { err(l, "void member '%s' has no value to match", p->name->c_str()); throw CompileError{}; }
      BX* c = tag ? binop(T::CaseEq, tag, mkConst(Value::mkInt(tag->ty->w, i), tag->ty, l), l) : nullptr; return both(c, p->a.empty() ? nullptr : patCond(p->a[0], in, s, kind, vars)); }
    case EK::Pattern: {
      if ((t->k != Type::Struct && t->k != Type::PStruct) || t->isUnion) { err(l, "a structure pattern needs a structure but the value has type %s", tyName(t).c_str()); throw CompileError{}; }
      size_t n = p->a.size() / 2, named = 0; for (size_t i = 0; i < n; i++) named += p->a[2 * i] != nullptr; if (named && named != n) { err(l, "a structure pattern mixes named and positional items"); throw CompileError{}; } if (!named && n != t->f.size()) { err(l, "the pattern has %zu items but the structure has %zu members", n, t->f.size()); throw CompileError{}; }
      BX* c = nullptr; vector<bool> seen(t->f.size()); for (size_t i = 0; i < n; i++) { size_t j = i; if (named) { Expr* k = p->a[2 * i]; for (j = 0; j < t->f.size() && t->f[j].name != k->name;) j++; if (j == t->f.size()) { err(k->loc, "structure has no member '%s'", k->name->c_str()); throw CompileError{}; } if (seen[j]) err(k->loc, "member '%s' is given twice", k->name->c_str()); seen[j] = true; }
        Field& f = t->f[j]; BX* m; if (t->k == Type::PStruct) m = partSel(v, f.off, f.ty->w, l, f.ty); else { m = mk(BO::Field, f.ty, l, {v}); m->n = (i64)j; } c = both(c, patCond(p->a[2 * i + 1], m, s, kind, vars)); } return c; }
    default: break; }
  BX* k = bindC(p, s, t); if (!k->isConst) { err(l, "a pattern must be a constant expression"); throw CompileError{}; } if (t->bits() && k->ty->bits() && kind != T::kw_case) { BX* b = mk(BO::Match, tyBit, l, {v, k}); b->t = kind; return b; }
  return binop(T::CaseEq, v, k, l);
}
Symbol* Elab::patVar(Scope* sc, Expr* p, Type* t) { if (t->k == Type::Void) { err(p->loc, "pattern variable '%s' has no value", p->name->c_str()); throw CompileError{}; } Symbol* y = declare(sc, Symbol::Local, p->name, p->loc); y->ty = t; y->state = 2; return y; }
BX* Elab::matchExpr(Expr* e, Scope* s, Scope*& sc) {   // 식 안의 cond_predicate. 패턴 변수는 맞춘 값의 부분을 가리키는 이름이 된다
  SrcLoc l = e->loc; static const Atom nm = intern("match$"); sc = mkScope(Scope::Block, nm, nullptr, s, l); sc->mod = s->mod; sc->automatic_ = true; sc->fn = nullptr; sc->fi = s->fi; vector<Expr*> cl; clauses(e, cl); BX* r = nullptr; auto add = [&](BX* c) { if (c) r = r ? binop(T::AndAnd, r, c, l) : c; };
  for (Expr* c : cl) { if (c->k != EK::Matches) { add(toBool(bind(c, sc))); continue; }
    BX* v = bind(c->a[0], sc); if (!pure(v)) { auto* h = new HoldEx; h->w = v->ty->w; BX* q = mk(BO::Match, tyBit, l, {v}); q->aux = h; add(q); v = mk(BO::LhsVal, v->ty, l); v->aux = h; }
    vector<std::pair<Expr*, BX*>> vars; add(patCond(c->a[1], v, sc, T::kw_case, vars)); for (auto& [p, b] : vars) patVar(sc, p, b->ty)->alias = b; }
  return r ? r : mkConst(Value::mkInt(1, 1), tyBit, l);
}
void Elab::matchCode(CodeGen& g, Expr* e, BX* v, T kind, Scope* sc, vector<int>& out) {   // 문장 안의 cond_predicate. 맞지 않을 때의 점프는 out에 모은다. 패턴 변수는 값의 복사본이다
  vector<Expr*> cl; clauses(e, cl); auto jf = [&](BX* c, SrcLoc l) { if (!c) return; Ex* q = rdBool(g, c); emit(g, Op::JF, l).e = q; out.push_back(here(g) - 1); };
  for (size_t i = 0; i < cl.size(); i++) { Expr* c = cl[i]; BX* x = v; Expr* p = c; if (!v || i) { if (c->k != EK::Matches) { jf(toBool(bind(c, sc)), c->loc); continue; } p = c->a[1]; x = bind(c->a[0], sc); if (!pure(x)) { if (g.log) g.log->push_back(x); x = slotTmp(g, x); } }
    vector<std::pair<Expr*, BX*>> vars; jf(patCond(p, x, sc, v && !i ? kind : T::kw_case, vars), p->loc);
    for (auto& [q, b] : vars) { Symbol* y = patVar(sc, q, b->ty); y->fi = g.fi; y->slot = g.fi->n++; Ex* r = rd(g, b); Instr& k = emit(g, Op::InitSlot, q->loc); k.t = (i32)y->slot; k.e = r; } }
}
void Elab::caseMatches(CodeGen& g, Stmt* st) {
  SrcLoc l = st->loc; BX* c = bind(st->e, g.sc); if (c->ty->k == Type::Void || c->op == BO::TypeR) { err(l, "invalid case expression"); throw CompileError{}; } if (!pure(c)) { if (g.log) g.log->push_back(c); c = slotTmp(g, c); }
  vector<int> ends; Stmt* def = nullptr; bool uq = st->qual == T::kw_unique || st->qual == T::kw_priority;
  for (auto& ci : st->cases) { if (ci.isDefault) { def = ci.body; continue; } if (ci.labels.size() != 1) { err(l, "a pattern matching case item takes one pattern"); throw CompileError{}; }
    Scope *sc = g.sc->blocks.at((const Stmt*)ci.labels[0]), *sv = g.sc; vector<int> no; matchCode(g, ci.labels[0], c, st->op, sc, no); g.sc = sc; stmt(g, ci.body); g.sc = sv; emit(g, Op::Jmp, l); ends.push_back(here(g) - 1); for (int j : no) g.c->i[j].t = here(g); }
  if (def) stmt(g, def); else if (uq) emit(g, Op::UniqueFail, l).p = g.sc; for (int j : ends) g.c->i[j].t = here(g);
}
