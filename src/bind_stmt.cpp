// 문장 -> 명령열, 이벤트 제어, 함수/프로세스 코드 생성
#include "elab.h"
#include "nodes.h"
#include "net.h"
using namespace ast;

Instr& Elab::emit(CodeGen& g, Op op, SrcLoc l) { g.c->i.emplace_back(); Instr& i = g.c->i.back(); i.op = op; i.loc = l; return i; }
Ex* Elab::rd(CodeGen& g, BX* b) { if (g.log) g.log->push_back(b); return lower(b); }
Ex* Elab::rdBool(CodeGen& g, BX* b) { toBool(b); if (g.log) g.log->push_back(b); return lowerBool(b); }
BX* Elab::localRef(Symbol* y, SrcLoc l) { BX* b = mk(BO::Local, y->ty, l); b->sym = y; return b; }
Symbol* Elab::tempVar(CodeGen& g, Type* t) { Symbol* y = new Symbol; y->k = Symbol::Local; y->name = intern("$tmp"); y->ty = t; y->state = 2; y->fi = g.fi; y->slot = g.fi->n++; y->sc = g.sc; return y; }
void Elab::popTo(CodeGen& g, size_t depth) { for (size_t d = g.depth; d > depth; d--) emit(g, Op::PopFrame, {}); }
void Elab::stmts(CodeGen& g, const vector<Stmt*>& v) { for (Stmt* s : v) stmt(g, s); }

// ---------------------------------------------------------------- 이벤트 제어
bool Elab::usesFrame(BX* b) { if (!b || b->isConst) return false; if (b->op == BO::Local || b->op == BO::This || b->op == BO::LhsVal) return true; for (BX* k : b->k) if (usesFrame(k)) return true; if (b->op == BO::Method && b->aux) return usesFrame(((WithInfo*)b->aux)->e); if (b->op == BO::Agg && b->aux) return usesFrame((BX*)b->aux); return false; }
void Elab::evExpr(EvCtl* c, Expr* e, Scope* s, Expr* extra) {
  Expr* x = e->k == EK::EdgeE ? e->a[0] : e; Expr* iff = e->k == EK::EdgeE && e->a.size() > 1 ? e->a[1] : extra; auto* it = new EvItem; it->c = c;
  if (e->k == EK::EdgeE) it->edge = e->op == T::kw_posedge ? E_POS : e->op == T::kw_negedge ? E_NEG : e->op == T::kw_edge ? E_BOTH : E_ANY;
  BX* b = plain(nameRef(x, s), s, x);
  if (b->op == BO::Clk && b->sym->k == Symbol::Clocking) b = clkEvent(b); else if (b->op == BO::ModR && b->sym && b->sym->k == Symbol::Sequence) b = seqEvent(b, s);
  if (b->op == BO::TypeR || b->op == BO::ScopeR || b->op == BO::ModR || b->ty->k == Type::Void) { err(x->loc, "event expression has no value"); throw CompileError{}; }
  if (b->ty->k == Type::Event) { if (it->edge) { err(x->loc, "edge is not allowed on a named event"); throw CompileError{}; } it->isEvent = true; c->isStatic = false; }
  else if (it->edge && !b->ty->bits()) { err(x->loc, "edge needs an integral expression"); throw CompileError{}; }
  if (it->edge && b->ty->w > 1) b = partSel(b, 0, 1, x->loc);
  it->e = lower(b); deps(b, it->deps); if (usesFrame(b)) c->isStatic = false; for (auto& d : it->deps) if (!d.sig) c->isStatic = false;
  if (iff) { BX* q = toBool(bind(iff, s)); it->iff = lowerBool(q); if (usesFrame(q)) c->isStatic = false; }
  if (!it->isEvent && b->ty->bits() && it->deps.size() == 1 && it->deps[0].sig) {
    Signal* sg; u32 lf, w; i64 ls; bool p; if (sigRef(b, sg, lf, ls, w, p)) { Dep& d = it->deps[0]; u32 vw = subValue(d.sig, d.l0, nullptr)->w; bool whole = d.hi < 0; if (it->edge) { u32 bit = whole ? 0 : (u32)d.lo; if (bit < 64) { it->simple = true; d.lo = (i32)bit; d.hi = (i32)bit; } } else if (whole || vw <= 64) it->simple = true; } }
  c->items.push_back(it);
}
EvCtl* Elab::evctl(const vector<Expr*>& ev, Scope* s, SrcLoc l) {
  auto* c = new EvCtl; c->loc = l; for (Expr* e : ev) evExpr(c, e, s); c->onlyEvent = c->items.size() == 1 && c->items[0]->isEvent && !c->items[0]->iff; if (c->isStatic) ctls.push_back(c); if (running && c->isStatic) c->registerStatic(); return c;
}
void Elab::logWrite(CodeGen& g, BX* l) { if (g.rw) { vector<BX*> t; lvTargets(l, t); g.rw->w.insert(g.rw->w.end(), t.begin(), t.end()); } }
void Elab::writeDeps(BX* l, vector<Dep>& d) {   // 이 좌변이 확실히 가리키는 신호 범위(동적 배열 인덱스면 없음)
  Signal* s; u32 lf, w; i64 ls; bool p; while (!sigRef(l, s, lf, ls, w, p)) { if (l->op != BO::Sel || l->k.empty()) return; l = l->k[0]; } deps(l, d);
}
EvCtl* Elab::levelCtl(const vector<BX*>& reads, SrcLoc l, const RWLog* rw) {
  auto* c = new EvCtl; c->loc = l; depSeen.clear(); vector<size_t> from; for (BX* b : reads) { from.push_back(c->deps.size()); deps(b, c->deps); } from.push_back(c->deps.size());
  if (rw) for (auto& sp : rw->spans) { vector<Dep> w; for (size_t i = sp.w0; i < sp.w1; i++) writeDeps(rw->w[i], w); for (size_t i = from[sp.r0]; i < from[sp.r1]; i++) { Dep& d = c->deps[i]; for (auto& q : w) if (d.sig && q.sig == d.sig && q.l0 <= d.l0 && q.l1 >= d.l1 && (q.hi < 0 || (d.hi >= 0 && q.lo <= d.lo && q.hi >= d.hi))) { d.l0 = 1; d.l1 = 0; break; } } }
  if (rw) c->deps.erase(std::remove_if(c->deps.begin(), c->deps.end(), [](const Dep& d) { return d.l0 > d.l1; }), c->deps.end());
  vector<Dep> u; for (auto& d : c->deps) { if (!d.sig) { c->isStatic = false; u.push_back(d); continue; } bool dup = false; for (auto& q : u) if (q.sig == d.sig && q.l0 <= d.l0 && q.l1 >= d.l1 && (q.hi < 0 || (d.hi >= 0 && q.lo <= d.lo && q.hi >= d.hi))) { dup = true; break; } if (!dup) u.push_back(d); } c->deps = u;
  if (c->isStatic) { ctls.push_back(c); if (running) c->registerStatic(); } return c;
}
void Elab::fnDeps(FuncInfo* f, vector<Dep>& d) {   // always_comb: 함수가 읽는 모듈 신호도 포함한다
  if (!f->decl || f->native) return; if (!f->compiled) compileFn(f); vector<Dep> t; for (BX* b : f->reads) { if (usesFrame(b)) { std::function<void(BX*)> sub = [&](BX* x) { if (!usesFrame(x)) deps(x, t); else for (BX* k : x->k) if (k) sub(k); }; sub(b); } else deps(b, t); }
  for (auto& x : t) if (x.sig && !(x.sig->sym && x.sig->sym->sc && x.sig->sym->sc->fn == f)) d.push_back(x);
}

// ---------------------------------------------------------------- 대입
void Elab::checkLhs(BX* l, bool nb, CodeGen& g, SrcLoc loc) {
  switch (l->op) {
    case BO::Concat: case BO::Agg: case BO::Stream: for (BX* k : l->k) checkLhs(k, nb, g, loc); return;
    case BO::Clk: return;
    default: break; }
  if (!isLv(l)) { err(loc, "invalid assignment target"); throw CompileError{}; } noteW(procW, l, loc);
  BX* r = l; bool dyn = false; while (r->op == BO::Sel || r->op == BO::Elem || r->op == BO::Field || r->op == BO::Slice || r->op == BO::StrIdx) { if (r->op == BO::Elem && r->k[0]->ty->k != Type::Fixed) dyn = true; r = r->k[0]; }
  Symbol* y = r->sym;
  if (r->flag2 && r->op == BO::Sig) err(loc, "'%s' is an input of the modport and cannot be assigned", y->name->c_str());
  if (r->op == BO::Sig && y && y->k == Symbol::Net) { err(loc, "'%s' is a net and cannot be assigned in procedural code", y->name->c_str()); throw CompileError{}; }
  if (y && y->isConst && !(g.fn && g.fn->isCtor && y->k == Symbol::Prop && !(y->vd && y->vd->init))) err(loc, "'%s' is a constant and cannot be assigned", y->name->c_str());
  if (r->op == BO::Sig && y && y->k == Symbol::Var && y->isPort && y->dir == Dir::In && y->sc->k != Scope::Func && opt.gen < 2009) err(loc, "input port '%s' cannot be assigned", y->name->c_str());
  if (nb && r->op == BO::Local && !(y && y->isRef)) err(loc, "automatic variable '%s' cannot be assigned with a nonblocking assignment", y->name->c_str());
  if (nb && dyn && r->op != BO::Prop) err(loc, "element of a dynamic array cannot be assigned with a nonblocking assignment");
}
BX* Elab::holdVal(CodeGen& g, BX* r, SrcLoc l) { auto* h = new HoldEx; h->w = r->ty->w; Ex* e = rd(g, r); Instr& i = emit(g, Op::Hold, l); i.e = e; i.p = &h->v; BX* b = mk(BO::LhsVal, r->ty, l); b->aux = h; return b; }
static BX* nthElem(Elab* E, BX* h, i64 i, SrcLoc l) {   // 배열 값의 왼쪽부터 i번째 원소. 색인은 값 자신의 범위를 따른다
  const Type* t = h->ty; i64 ix = t->k != Type::Fixed ? i : t->l <= t->r ? t->l + i : t->l - i; return E->sel(h, E->mkConst(Value::mkInt(32, (u64)ix), tyInt, l), l);
}
static BX* sliceElem(Elab* E, BX* s, u32 i, SrcLoc l) {   // Slice의 i번째 원소
  BX* a = s->k[0]; Type* t = a->ty; if (s->k.size() == 1) { i64 p = s->n + i; i64 ix = t->k == Type::Fixed ? (t->l <= t->r ? t->l + p : t->l - p) : p; return E->sel(a, E->mkConst(Value::mkInt(32, (u64)ix), tyInt, l), l); }
  i64 L = t->k == Type::Fixed ? t->l : 0; bool asc = t->k != Type::Fixed || t->l <= t->r;   // pos = idx*n2+n+i
  BX* ix = E->binop(T::Plus, E->conv(s->k[1], tyInt, l), E->mkConst(Value::mkInt(32, (u64)(asc ? s->n + L + i : L - s->n - (i64)i)), tyInt, l), l); return E->sel(a, ix, l);
}
void Elab::assignBX(CodeGen& g, BX* l, BX* r, SrcLoc loc) {
  if (g.log) logWrite(g, l);
  if (g.log) { g.log->push_back(r); vector<BX*> t; lvTargets(l, t); for (BX* x : t) if (x->op == BO::Sel || x->op == BO::Elem || x->op == BO::Slice) { std::function<void(BX*)> ix = [&](BX* q) { if (q->op == BO::Elem || q->op == BO::Sel || q->op == BO::Slice) { for (size_t i = 1; i < q->k.size(); i++) g.log->push_back(q->k[i]); ix(q->k[0]); } else if (q->op == BO::Field) ix(q->k[0]); }; ix(x); } }
  struct L { vector<BX*>*& l; vector<BX*>* s; L(vector<BX*>*& a) : l(a), s(a) { l = nullptr; } ~L() { l = s; } } guard(g.log);
  if (l->op == BO::Clk) { clkDrive(g, l, r, loc); return; }
  if (l->op == BO::StrIdx) { BX* m = mk(BO::Method, tyVoid, loc, {l->k[0], l->k[1], r}); m->name = intern("putc"); emit(g, Op::Eval, loc).e = lower(m); return; }
  if (l->op == BO::Concat) {
    bool simple = true; vector<BX*> t; std::function<void(BX*)> fl = [&](BX* x) { if (x->op == BO::Concat) for (BX* k : x->k) fl(k); else { t.push_back(x); if (x->op == BO::StrIdx || x->op == BO::Clk || x->op == BO::Stream || x->op == BO::Slice) simple = false; } }; fl(l);
    if (simple) { auto* m = new MultiAsg; u32 off = l->ty->w; for (BX* x : t) { off -= x->ty->w; m->p.push_back({lowerL(x), off, x->ty->w, l->ty->four && !x->ty->four}); } Ex* e = lower(r); Instr& i = emit(g, Op::AsgMulti, loc); i.e = e; i.w = l->ty->w; i.p = m; return; }
    BX* h = holdVal(g, r, loc); u32 off = l->ty->w; for (BX* x : t) { off -= x->ty->w; assignBX(g, x, conv(partSel(h, off, x->ty->w, loc), x->ty, loc, true), loc); } return; }
  if (l->op == BO::Agg) { BX* h = holdVal(g, r, loc); for (size_t i = 0; i < l->k.size(); i++) { BX* v; if (l->ty->k == Type::Struct) { v = mk(BO::Field, l->ty->f[i].ty, loc, {h}); v->n = (i64)i; } else v = nthElem(this, h, (i64)i, loc); assignBX(g, l->k[i], assignConv(v, l->k[i]->ty, loc), loc); } return; }
  if (l->op == BO::Slice) { if (l->k.size() == 3) { err(loc, "assignment to a queue slice is not supported"); throw CompileError{}; } BX* h = holdVal(g, r, loc); for (u32 i = 0; i < l->sw; i++) { BX* v = nthElem(this, h, i, loc); assignBX(g, sliceElem(this, l, i, loc), v, loc); } return; }
  if (l->op == BO::Stream) {
    if (l->flag) { Ex* e = lower(r); auto* m = new MultiAsg; for (BX* k : l->k) m->p.push_back({lowerL(k), 0, 0}); auto* tys = new vector<Type*>; for (BX* k : l->k) tys->push_back(k->ty); streamUnpack(g, e, r->ty, m, tys, l->t == T::Shl ? (u32)l->n : 0, loc); return; }
    BX* v = r; if (!v->ty->bits()) { v = conv(v, tyBits(l->ty->w, false, true), loc, true); } else if (v->ty->w < l->ty->w) { err(loc, "source has fewer bits (%u) than the stream (%u)", v->ty->w, l->ty->w); throw CompileError{}; } else if (v->ty->w > l->ty->w) v = partSel(v, v->ty->w - l->ty->w, l->ty->w, loc);
    BX* s = mk(BO::Stream, l->ty, loc, {v}); s->t = l->t; s->n = l->n; BX* h = holdVal(g, s, loc); u32 off = l->ty->w; for (BX* k : l->k) { u32 kw; { std::function<u32(const Type*)> bw = [&](const Type* t) -> u32 { if (t->bits()) return t->w; if (t->k == Type::Fixed) return bw(t->el) * t->count(); u32 n = 0; for (auto& f : t->f) n += bw(f.ty); return n; }; kw = bw(k->ty); } off -= kw; assignBX(g, k, conv(partSel(h, off, kw, loc), k->ty, loc, true), loc); } return; }
  Lx* lx = nullptr; Ex* e = lower(r);
  if (!pure(l)) { Instr& i = emit(g, Op::AsgOp, loc); i.e = e; i.l = lowerL(l); i.w = l->ty->w; return; }
  if (l->ty->bits()) {
    lx = lowerL(l);
    if (auto* s = dynamic_cast<SigLx*>(lx)) if (!s->l.part && s->l.leaf == 0 && s->l.sig->ty->bits() && l->ty->w <= 64) { Instr& i = emit(g, Op::AsgSig64, loc); i.e = e; i.p = s->l.sig; return; }
    if (auto* s = dynamic_cast<LocalLx*>(lx)) if (s->d == 0 && l->ty->w <= 64) { Instr& i = emit(g, Op::AsgLoc, loc); i.e = e; i.t = (i32)s->s; i.w = l->ty->w; return; }
    Instr& i = emit(g, Op::Asg, loc); i.e = e; i.l = lx; i.w = l->ty->w; return; }
  Instr& i = emit(g, Op::AsgVal, loc); i.e = e; i.l = lowerL(l);
}
BX* Elab::slotTmp(CodeGen& g, BX* v) {   // 값을 프레임의 임시 자리에 담고 그 자리를 가리키는 식을 돌려준다
  Symbol* y = new Symbol; y->k = Symbol::Local; y->name = intern("tmp$"); y->loc = v->loc; y->ty = v->ty; y->state = 2; y->fi = g.fi; y->slot = g.fi->n++; Instr& i = emit(g, Op::InitSlot, v->loc); i.t = (i32)y->slot; i.e = lower(v); BX* b = mk(BO::Local, v->ty, v->loc); b->sym = y; return b;
}
BX* Elab::freezeIdx(CodeGen& g, BX* l, bool all) {   // 복합 대입의 왼쪽에 부작용이 있으면 첨자와 객체를 한 번만 계산해 둔다 (11.4.1). all: 오른쪽에 부작용이 있어 순수한 식도 담는다
  if (l->k.empty() || (!all && pure(l))) return l; if (all && l->ty->handle() && pure(l)) return slotTmp(g, l); BX* r = new BX(*l); if (l->op == BO::Call || l->op == BO::Method || l->op == BO::Sys) return slotTmp(g, l);
  bool part = l->op == BO::Concat || l->op == BO::Agg || l->op == BO::Stream; for (size_t i = 0; i < r->k.size(); i++) if (r->k[i] && !r->k[i]->isConst && (all || !pure(r->k[i]))) r->k[i] = part ? freezeIdx(g, r->k[i], all) : i == 0 ? (all && r->k[i]->ty->handle() && r->k[i]->op != BO::This ? slotTmp(g, r->k[i]) : freezeIdx(g, r->k[i], all)) : slotTmp(g, r->k[i]); return r;
}
void Elab::assign(CodeGen& g, Expr* le, Expr* re, T op, SrcLoc loc) {
  BX* l = le->k == EK::Pattern ? nullptr : bind(le, g.sc);
  if (!l) { BX* r0 = re->k == EK::Pattern ? nullptr : bind(re, g.sc); if (!r0 && !le->ty) { err(loc, "the type of the assignment pattern is not known"); throw CompileError{}; } l = bindLvPattern(le, g.sc, r0 ? r0->ty : type(le->ty, g.sc)); }
  checkLhs(l, false, g, loc); asgName = l->sym ? l->sym->name : nullptr; BX* r = bind(re, g.sc, l->ty); if (op != T::Assign) { if (!pure(r)) l = freezeIdx(g, l, true); else if (!pure(l)) l = freezeIdx(g, l); }
  if (op != T::Assign) { r = asgOp(l, op, r, loc); assignBX(g, l, r, loc); return; }
  if (l->op == BO::Stream) { if (!(r->ty->bits() || r->ty->aggr() || r->ty->k == Type::Str)) { err(loc, "invalid source for a stream assignment"); throw CompileError{}; } assignBX(g, l, r, loc); return; }
  assignBX(g, l, assignConv(r, l->ty, loc), loc);
}
void Elab::nba(CodeGen& g, BX* l, BX* r, SrcLoc loc, Expr* delay) {
  if (l->op == BO::Clk) { clkDrive(g, l, r, loc); return; }
  if (l->op == BO::Agg || l->op == BO::Slice || (l->op == BO::Stream && !l->flag)) {   // 원소별로 나눈다
    if (l->op == BO::Stream) { BX* v = r; if (v->ty->bits() && v->ty->w > l->ty->w) v = partSel(v, v->ty->w - l->ty->w, l->ty->w, loc); BX* s = mk(BO::Stream, l->ty, loc, {v}); s->t = l->t; s->n = l->n; BX* c = mk(BO::Concat, l->ty, loc, l->k); nba(g, c, s, loc, delay); return; }
    BX* h = holdVal(g, r, loc); u32 n = l->op == BO::Slice ? l->sw : (u32)l->k.size(); for (u32 i = 0; i < n; i++) { BX* t = l->op == BO::Slice ? sliceElem(this, l, i, loc) : l->k[i]; BX* v; if (l->ty->k == Type::Struct) { v = mk(BO::Field, l->ty->f[i].ty, loc, {h}); v->n = i; } else v = nthElem(this, h, i, loc); nba(g, t, assignConv(v, t->ty, loc), loc, delay); } return; }
  Ex* e = rd(g, r); Ex* d = nullptr; if (delay) d = lower(assignConv(bind(delay, g.sc), tyReal, loc));
  if (g.log) { deps_log(g, l); if (g.isComb) logWrite(g, l); }   // @*는 nonblocking 대입의 대상을 감시 목록에 남긴다
  if (l->op == BO::Concat) { auto* m = new MultiAsg; u32 off = l->ty->w; std::function<void(BX*)> fl = [&](BX* x) { if (x->op == BO::Concat) { for (BX* k : x->k) fl(k); return; } off -= x->ty->w; m->p.push_back({lowerL(x), off, x->ty->w, l->ty->four && !x->ty->four}); }; fl(l); Instr& i = emit(g, Op::NbaMulti, loc); i.e = e; i.e2 = d; i.p = m; i.w = l->ty->w; return; }
  Lx* lx = lowerL(l); if (!d && l->ty->bits() && l->ty->w <= 64) if (auto* s = dynamic_cast<SigLx*>(lx)) if (!s->l.part && s->l.leaf == 0 && s->l.sig->ty->bits()) { Instr& i = emit(g, Op::NbaSig64, loc); i.e = e; i.p = s->l.sig; i.w = l->ty->w; return; }
  Instr& i = emit(g, Op::Nba, loc); i.e = e; i.e2 = d; i.l = lx; i.w = l->ty->w; i.fl = l->ty->bits();
}
void Elab::deps_log(CodeGen& g, BX* l) { vector<BX*> t; lvTargets(l, t); for (BX* x : t) for (BX* q = x; q->op == BO::Elem || q->op == BO::Sel || q->op == BO::Slice || q->op == BO::Field; q = q->k[0]) for (size_t i = 1; i < q->k.size(); i++) g.log->push_back(q->k[i]); }

// ---------------------------------------------------------------- 문장
void Elab::delayInstr(CodeGen& g, Expr* e, SrcLoc l) {
  g.blocks = true; BX* b = bind(e, g.sc); if (!b->ty->bits() && !b->ty->isReal()) { err(l, "delay must be a number"); throw CompileError{}; } if (b->ty->isReal()) b = conv(b, tyReal, l);
  Instr& i = emit(g, Op::Delay, l); i.w = (u32)b->ty->sg; if (b->isConst) { i.fl = 1; i.p = (void*)scaleDelay(b->cv, b->ty->sg, g.sc); } else { i.e = lower(b); i.p = g.sc; }
}
void Elab::blockDecls(CodeGen& g, Scope* s) {
  for (size_t k = 0; k < s->order.size(); k++) { Symbol* y = s->order[k];
    if (y->k == Symbol::Local && y->vd) { resolve(y); if (y->ty->k == Type::Void) err(y->loc, "variable '%s' has void type", y->name->c_str());
      if (y->vd->init) { BX* v = assignConv(bind(y->vd->init, s, y->ty), y->ty, y->loc, "initialization"); Ex* e = rd(g, v); Instr& i = emit(g, Op::InitSlot, y->loc); i.t = (i32)y->slot; i.e = e; }
      else { Instr& i = emit(g, Op::InitSlot, y->loc); i.t = (i32)y->slot; i.p = new Value(defVal(y->ty)); i.fl = y->ty->k == Type::Event || y->ty->aggr(); i.e2 = (Ex*)y->ty; } }
    else if (y->k == Symbol::Var && y->vd && y->vd->init && y->vd->life == 0 && !s->automatic_ && opt.gen >= 2009 && s->k == Scope::Block && false) {} }
}
void Elab::stmt(CodeGen& g, Stmt* st) {
  try { body(g, st); } catch (CompileError&) { if (quietBind || diag.errors >= diag.maxErrors) throw; if (!diag.errors) throw; }
}
void Elab::loopBody(CodeGen& g, Stmt* b, int contTarget) {
  g.loops.push_back({{}, {}, g.depth, g.forkDepth}); stmt(g, b); int c = contTarget >= 0 ? contTarget : here(g); for (int i : g.loops.back().cont) g.c->i[i].t = c;
}
static bool hasFork(const Stmt* s) { if (!s) return false; if (s->k == SK::Fork) return true; if (s->k == SK::RandSequence) { bool h = false; rsCodes(s, [&](Stmt* b) { h |= hasFork(b); }); return h; } if (hasFork(s->s1) || hasFork(s->s2)) return true; for (Stmt* b : s->body) if (hasFork(b)) return true; for (auto& c : s->cases) if (hasFork(c.body)) return true; return false; }
void Elab::body(CodeGen& g, Stmt* st) {
  if (!st) return; SrcLoc l = st->loc; auto blocking = [&](const char* what) { g.blocks = true; if ((g.fn && !g.fn->isTask && !g.forkDepth) || g.isFinal) { err(l, "%s is not allowed in %s", what, g.isFinal ? "a final block" : "a function"); throw CompileError{}; } if ((g.isComb || (g.kind == T::kw_always_ff && here(g))) && !g.forkDepth) { err(l, "%s is not allowed in %s", what, tokName(g.kind)); throw CompileError{}; } };
  struct Span { CodeGen& g; bool on; size_t r, w; ~Span() { if (on && g.rw && g.log == &g.rw->r && g.rw->w.size() > w) g.rw->spans.push_back({r, g.rw->r.size(), w, g.rw->w.size()}); } } span{g, g.rw && g.log == &g.rw->r && (st->k == SK::Block || st->k == SK::For), g.rw ? g.rw->r.size() : 0, g.rw ? g.rw->w.size() : 0};
  Scope* save = g.sc; auto it = g.sc->blocks.find(st); if (it != g.sc->blocks.end()) g.sc = it->second; struct R { CodeGen& g; Scope* s; ~R() { g.sc = s; } } restore{g, save};
  auto jmp = [&](int t) { emit(g, Op::Jmp, l).t = t; }; auto jf = [&](BX* c) { Ex* e = rdBool(g, c); emit(g, Op::JF, l).e = e; return here(g) - 1; };
  auto endLoop = [&](int exit) { int e = here(g); if (exit >= 0) g.c->i[exit].t = e; for (int i : g.loops.back().brk) g.c->i[i].t = e; g.loops.pop_back(); };
  switch (st->k) {
    case SK::Null: case SK::Decl: case SK::Timing: return;
    case SK::Block: {
      Scope* s = g.sc; if (s == save) { stmts(g, st->body); return; }
      u32 start = (u32)here(g); bool fr = s->fi != g.fi; FrameInfo* sf = g.fi; FrameInfo* cf = curFi; g.encl.push_back({s, g.depth, g.forkDepth, (!g.fn || !g.fn->isTask) && !hasFork(st), {}}); if (fr) { emit(g, Op::PushFrame, l).p = s->fi; g.fi = curFi = s->fi; g.depth++; }
      struct Pop { CodeGen& g; ~Pop() { g.encl.pop_back(); } } pop{g};
      blockDecls(g, s); stmts(g, st->body); if (fr) { emit(g, Op::PopFrame, l); g.fi = sf; curFi = cf; g.depth--; } g.c->blocks.push_back({s, start, (u32)here(g), sf}); blockCode[s] = g.c; for (int j : g.encl.back().out) g.c->i[j].t = here(g); return; }
    case SK::Fork: forkStmt(g, st); return;
    case SK::If: {
      if (hasMatch(st->e)) { Scope* sc = g.sc->blocks.at((const Stmt*)st->e); vector<int> no; matchCode(g, st->e, nullptr, T::kw_case, sc, no); Scope* sv = g.sc; g.sc = sc; stmt(g, st->s1); g.sc = sv; bool uq = st->qual != T::Eof && st->qual != T::kw_unique0; if (st->s2 && st->s2->k == SK::If && st->s2->qual == T::Eof) st->s2->qual = st->qual; int j = -1; if (st->s2 || uq) { jmp(0); j = here(g) - 1; } for (int k : no) g.c->i[k].t = here(g); if (st->s2) stmt(g, st->s2); else if (uq) emit(g, Op::UniqueFail, l).p = g.sc; if (j >= 0) g.c->i[j].t = here(g); return; }
      BX* c = toBool(bind(st->e, g.sc)); bool u = st->qual != T::Eof && st->qual != T::kw_unique0; if (c->isConst && !u) { bool v = c->cv.isTrue(); if (v) stmt(g, st->s1); else stmt(g, st->s2); return; }
      int f = jf(c); stmt(g, st->s1); if (st->s2) { if (st->s2->k == SK::If && st->s2->qual == T::Eof && st->qual != T::Eof) st->s2->qual = st->qual; jmp(0); int j = here(g) - 1; g.c->i[f].t = here(g); stmt(g, st->s2); g.c->i[j].t = here(g); } else if (u) { jmp(0); int j = here(g) - 1; g.c->i[f].t = here(g); emit(g, Op::UniqueFail, l).p = g.sc; g.c->i[j].t = here(g); } else g.c->i[f].t = here(g); return; }
    case SK::Case: caseStmt(g, st); return;
    case SK::For: {
      Scope* s = g.sc; bool fr = s != save && s->fi != g.fi; FrameInfo *sf = g.fi, *cf = curFi; if (fr) { emit(g, Op::PushFrame, l).p = s->fi; g.fi = curFi = s->fi; g.depth++; } if (s != save) blockDecls(g, s); stmts(g, st->body);
      int top = here(g), ex = -1; if (st->e) { BX* c = toBool(bind(st->e, g.sc)); if (!c->isConst || !c->cv.isTrue()) ex = jf(c); } loopBody(g, st->s1, -1); if (st->s2) stmts(g, st->s2->body); jmp(top); endLoop(ex); if (fr) { emit(g, Op::PopFrame, l); g.fi = sf; curFi = cf; g.depth--; } return; }
    case SK::While: { int top = here(g), ex = -1; BX* c = toBool(bind(st->e, g.sc)); if (!c->isConst || !c->cv.isTrue()) ex = jf(c); loopBody(g, st->s1, top); jmp(top); endLoop(ex); return; }
    case SK::DoWhile: { int top = here(g); loopBody(g, st->s1, -1); BX* c = bind(st->e, g.sc); Ex* e = rdBool(g, c); Instr& i = emit(g, Op::JT, l); i.e = e; i.t = top; endLoop(-1); return; }
    case SK::Forever: { int top = here(g); loopBody(g, st->s1, top); jmp(top); endLoop(-1); return; }
    case SK::Repeat: { BX* c = bind(st->e, g.sc); if (c->ty->isReal()) c = conv(c, tyInteger, l); if (!c->ty->bits()) { err(l, "repeat count must be an integer"); throw CompileError{}; } Ex* e = rd(g, c); u32 slot = g.fi->n++; Instr& i = emit(g, Op::RepInit, l); i.t = (i32)slot; i.e = e; i.w = c->ty->w; i.fl = c->ty->sg; int top = here(g); emit(g, Op::RepTest, l).t = (i32)slot; loopBody(g, st->s1, top); jmp(top); g.c->i[top].t2 = here(g); endLoop(-1); return; }
    case SK::Foreach: foreachStmt(g, st); return;
    case SK::Break: case SK::Continue: { if (st->k == SK::Break && (g.loops.empty() || g.loops.back().fork != g.forkDepth) && rsJump(g, st)) return; if (g.loops.empty() || g.loops.back().fork != g.forkDepth) { err(l, "'%s' outside a loop", st->k == SK::Break ? "break" : "continue"); throw CompileError{}; } popTo(g, g.loops.back().depth); jmp(0); (st->k == SK::Break ? g.loops.back().brk : g.loops.back().cont).push_back(here(g) - 1); return; }
    case SK::Return: { if (rsJump(g, st)) return;
      if (!g.fn) { err(l, "'return' outside a function or task"); throw CompileError{}; } if (g.forkDepth) { err(l, "'return' is not allowed inside a fork"); throw CompileError{}; }
      if (st->e) { if (g.fn->isTask || g.fn->ret->k == Type::Void || g.fn->isCtor) { err(l, "'%s' does not return a value", g.fn->name->c_str()); throw CompileError{}; } asgName = g.fn->name; BX* r = assignConv(bind(st->e, g.sc, g.fn->ret), g.fn->ret, l, "return value"); assignBX(g, symRef(g.fn->retSym, l, g.sc), r, l); }
      else if (!g.fn->isTask && !g.fn->isCtor && g.fn->ret->k != Type::Void) { err(l, "'return' needs a value"); throw CompileError{}; }
      popTo(g, 0); jmp(0); g.rets.push_back(here(g) - 1); return; }
    case SK::Assign: {
      if (!st->s2) { assign(g, st->e, st->e2, st->op, l); return; }
      blocking("a delayed assignment"); BX* lv = bind(st->e, g.sc); checkLhs(lv, false, g, l); BX* r = assignConv(bind(st->e2, g.sc, lv->ty), lv->ty, l); Symbol* t = tempVar(g, lv->ty); BX* tr = localRef(t, l); Ex* e = rd(g, r); Instr& i = emit(g, Op::InitSlot, l); i.t = (i32)t->slot; i.e = e; waitCtl(g, st, l); assignBX(g, lv, tr, l); return; }
    case SK::NbAssign: {
      if (g.fn && !g.fn->isTask && false) {} BX* lv = st->e->k == EK::Pattern ? bindLvPattern(st->e, g.sc, bind(st->e2, g.sc)->ty) : bind(st->e, g.sc); checkLhs(lv, true, g, l); BX* r = bind(st->e2, g.sc, lv->ty); if (lv->op != BO::Stream) r = assignConv(r, lv->ty, l);
      if (st->s2 && st->s2->k == SK::EventCtl) { std::function<void(Expr*)> chk = [&](Expr* e) { if (!e) return; if (e->k == EK::Ident) { Symbol* y = find(g.sc, e->name, true); if (y && y->k == Symbol::Local) err(e->loc, "automatic variable '%s' cannot be used in the event control of a nonblocking assignment", e->name->c_str()); } for (Expr* x : e->a) chk(x); }; for (Expr* e : st->s2->list) chk(e); }
      if (!st->s2) { nba(g, lv, r, l, nullptr); return; } if (st->s2->k == SK::Delay) { nba(g, lv, r, l, st->e3); return; }
      if (lv->op == BO::Clk) { nba(g, lv, r, l, nullptr); return; }
      // a <= @(ev) b: 값을 붙잡은 뒤 따로 도는 스레드가 기다렸다가 대입한다
      FrameInfo *nf = new FrameInfo, *sf = g.fi, *cf = curFi; nf->up = g.fi; Ex* e = rd(g, r); auto* h = new HoldEx; { Instr& i = emit(g, Op::Hold, l); i.e = e; i.p = &h->v; } auto* fk = new ForkInfo; fk->kind = T::kw_join_none; emit(g, Op::Fork, l).p = fk; int fi = here(g) - 1; fk->br.push_back({(u32)here(g), nf}); g.fi = curFi = nf; g.forkDepth++; bool sb = g.blocks;
      Symbol* t = tempVar(g, lv->ty); { Instr& i = emit(g, Op::InitSlot, l); i.t = (i32)t->slot; i.e = h; } fk->br[0].pc = (u32)here(g) - 1; g.c->i[fi].fl = 3; waitCtl(g, st, l); nba(g, lv, localRef(t, l), l, nullptr); emit(g, Op::ForkEnd, l); g.forkDepth--; g.blocks = sb; g.fi = sf; curFi = cf; g.c->i[fi].t = here(g); return; }
    case SK::Expr: callStmt(g, st->e, false); return;
    case SK::Delay: blocking("a delay"); delayInstr(g, st->e, l); stmt(g, st->s1); return;
    case SK::CycleDelay: blocking("a cycle delay"); cycleDelay(g, st->e, l); stmt(g, st->s1); return;
    case SK::EventCtl: {
      blocking("an event control");
      if (!st->list.empty()) { EvCtl* c = evctl(st->list, g.sc, l); emit(g, Op::WaitEv, l).p = c; stmt(g, st->s1); return; }
      emit(g, Op::WaitEv, l); int w = here(g) - 1; RWLog rw, *srw = g.rw; vector<BX*>& log = rw.r; vector<BX*>* sv = g.log; g.log = &log; g.rw = &rw; stmt(g, st->s1); g.log = sv; g.rw = srw; if (sv) sv->insert(sv->end(), log.begin(), log.end()); depFn = false; EvCtl* c = levelCtl(log, l, &rw); g.c->i[w].p = c; if (c->deps.empty()) warnAt(l, "@* has no signals to wait for"); return; }
    case SK::Wait: {
      blocking("a wait statement"); BX* c = toBool(plain(bind(st->e, g.sc), g.sc, st->e)); int top = here(g); Ex* e = lowerBool(c); Instr& i = emit(g, Op::JT, l); i.e = e; EvCtl* ct = levelCtl({c}, l); emit(g, Op::WaitEv, l).p = ct; jmp(top); g.c->i[top].t = here(g); stmt(g, st->s1); return; }
    case SK::WaitFork: blocking("wait fork"); emit(g, Op::WaitFork, l); return;
    case SK::DisableFork: emit(g, Op::DisableFork, l); return;
    case SK::WaitOrder: waitOrder(g, st); return;
    case SK::Disable: {
      BX* b = nameRef(st->e, g.sc); auto* d = new DisableTgt; if (b->op == BO::ScopeR && b->sc && b->sc->k == Scope::Block) d->block = b->sc; else if (b->op == BO::Func) { if (!b->fn->isTask) { err(l, "only blocks and tasks can be disabled"); throw CompileError{}; } d->fn = b->fn; } else if (b->op == BO::Clk || b->op == BO::ModR) return; else { err(l, "only named blocks and tasks can be disabled"); throw CompileError{}; }
      if (d->block) for (size_t k = g.encl.size(); k-- > 0;) { auto& e = g.encl[k]; if (e.fork != g.forkDepth || !e.jump) break; if (e.s != d->block) continue; popTo(g, e.depth); jmp(0); e.out.push_back(here(g) - 1); return; }   // 자신을 감싼 블록은 점프로 빠져나온다
      emit(g, Op::Disable, l).p = d; return; }
    case SK::Trigger: case SK::NbTrigger: {
      BX* b = bind(st->e, g.sc); if (b->ty->k != Type::Event) { err(l, "'->' needs a named event"); throw CompileError{}; } Ex* e = lower(b);
      if (st->k == SK::NbTrigger && st->s2 && st->s2->k == SK::EventCtl) { FrameInfo *nf = new FrameInfo, *sf = g.fi, *cf = curFi; nf->up = g.fi; auto* fk = new ForkInfo; fk->kind = T::kw_join_none; emit(g, Op::Fork, l).p = fk; int fi = here(g) - 1; fk->br.push_back({(u32)here(g), nf}); g.fi = curFi = nf; g.forkDepth++; waitCtl(g, st, l); emit(g, Op::Trigger, l).e = lower(b); emit(g, Op::ForkEnd, l); g.forkDepth--; g.fi = sf; curFi = cf; g.c->i[fi].t = here(g); return; }
      Ex* d = nullptr; if (st->s2 && st->e3) d = lower(assignConv(bind(st->e3, g.sc), tyReal, l)); Instr& i = emit(g, st->k == SK::Trigger ? Op::Trigger : Op::NbTrigger, l); i.e = e; i.e2 = d; i.p = g.sc; return; }
    case SK::ProcAssign: case SK::Force: case SK::Deassign: case SK::Release: forceStmt(g, st); return;
    case SK::Assert: case SK::Assume: case SK::Cover: if (opt.assertions) assertStmt(g, st); return;
    case SK::ConcurrentAssert: if (opt.assertions) bindAssert(g.sc, st->item, &g); return;
    case SK::Expect: blocking("expect"); bindAssert(g.sc, st->item, &g); return;
    case SK::RandCase: {   // 가중치 합 안에서 하나를 고른다
      auto* e = new RandCaseEx; e->w = 32; for (auto& c : st->cases) { BX* w = bind(c.labels[0], g.sc); e->k.push_back(lower(conv(w, tyBits(64, false, false), l))); } u32 slot = g.fi->n++; Instr& i = emit(g, Op::InitSlot, l); i.t = (i32)slot; i.e = e; vector<int> ends; auto* ci = new CaseInfo; ci->kind = T::kw_case; ci->w = 32; Ex* se = new Loc0Ex(slot); se->w = 32; ci->e = se; emit(g, Op::Case, l).p = ci;
      for (size_t k = 0; k < st->cases.size(); k++) { ci->it.push_back({nullptr, {k, 0}, true, here(g)}); stmt(g, st->cases[k].body); jmp(0); ends.push_back(here(g) - 1); } for (int j : ends) g.c->i[j].t = here(g); ci->dflt = here(g); return; }
    case SK::RandSequence: randSeq(g, st); return; case SK::RsItem: rsItem(g, st); return;
  }
}
void Elab::waitCtl(CodeGen& g, Stmt* st, SrcLoc l) {   // 대입 안의 지연/이벤트
  if (st->s2->k == SK::Delay) { delayInstr(g, st->e3, l); return; } if (st->s2->k == SK::CycleDelay) { cycleDelay(g, st->e3, l); return; }
  g.blocks = true; EvCtl* c = evctl(st->s2->list, g.sc, l); if (!st->repeatCtl) { emit(g, Op::WaitEv, l).p = c; return; }
  BX* n = bind(st->e3, g.sc); u32 slot = g.fi->n++; Ex* e = lower(n); Instr& i = emit(g, Op::RepInit, l); i.t = (i32)slot; i.e = e; i.w = n->ty->w; i.fl = n->ty->sg; int top = here(g); emit(g, Op::RepTest, l).t = (i32)slot; emit(g, Op::WaitEv, l).p = c; emit(g, Op::Jmp, l).t = top; g.c->i[top].t2 = here(g);
}
BX* Elab::bindLvPattern(Expr* e, Scope* s, Type* t) {
  if (e->ty) t = type(e->ty, s); vector<Expr*> x; for (size_t i = 0; i + 1 < e->a.size(); i += 2) { if (e->a[i]) { err(e->loc, "keys are not allowed in an assignment target"); throw CompileError{}; } x.push_back(e->a[i + 1]); }
  size_t n = t->k == Type::Fixed ? t->count() : t->k == Type::Struct || t->k == Type::PStruct ? t->f.size() : t->k == Type::PArray ? t->count() : 0; if (n != x.size()) { err(e->loc, "assignment target has %zu items but the value has %zu", x.size(), n); throw CompileError{}; }
  BX* b = mk(t->bits() ? BO::Concat : BO::Agg, t, e->loc); for (size_t i = 0; i < n; i++) { Type* et = t->k == Type::Fixed || t->k == Type::PArray ? t->el : t->f[i].ty; b->k.push_back(x[i]->k == EK::Pattern ? bindLvPattern(x[i], s, et) : bind(x[i], s)); if (t->bits() && b->k.back()->ty->w != et->w) err(e->loc, "assignment pattern item width mismatch"); } return b;
}
void Elab::caseStmt(CodeGen& g, Stmt* st) {
  SrcLoc l = st->loc; if (st->matches) { caseMatches(g, st); return; } BX* c = bind(st->e, g.sc); vector<int> ends; bool uq = st->qual == T::kw_unique || st->qual == T::kw_priority; bool bits = c->ty->bits() && !st->inside; vector<vector<BX*>> labs(st->cases.size()); u32 w = c->ty->bits() ? c->ty->w : 0; bool sg = c->ty->sg; Stmt* def = nullptr; size_t defI = 0;
  if (!c->ty->bits() && (c->ty->aggr() || c->op == BO::TypeR || c->ty->k == Type::Void)) { if (c->op != BO::TypeR) { err(l, "invalid case expression"); throw CompileError{}; } }
  for (size_t i = 0; i < st->cases.size(); i++) { auto& ci = st->cases[i]; if (ci.isDefault) { def = ci.body; defI = i; } if (!st->inside) for (Expr* x : ci.labels) { BX* b = bind(x, g.sc, c->ty); labs[i].push_back(b); if (!b->ty->bits()) bits = false; else { w = std::max(w, b->ty->w); sg = sg && b->ty->sg; } } }
  if (c->op == BO::TypeR) { for (auto& v : labs) for (BX* b : v) if (b->op != BO::TypeR || st->inside) { err(l, "a type can only be compared with another type"); throw CompileError{}; } bits = false; }   // 6.23: 골라진 항목만 남긴다
  if (c->op == BO::TypeR) { for (size_t i = 0; i < labs.size(); i++) for (BX* b : labs[i]) if (tyMatch(c->ty, b->ty)) { stmt(g, st->cases[i].body); return; } if (def) stmt(g, def); else if (uq) emit(g, Op::UniqueFail, l).p = g.sc; return; }
  bool real = c->ty->isReal(), num = !st->inside && (real || c->ty->bits()); for (auto& v : labs) for (BX* b : v) { real |= b->ty->isReal(); num &= b->ty->isReal() || b->ty->bits(); }
  if (real && num) { c = conv(c, tyReal, l); for (auto& v : labs) for (BX*& b : v) b = conv(b, tyReal, l); }   // 하나라도 실수면 모두 실수로 비교한다 (12.5)
  auto jmp = [&] { emit(g, Op::Jmp, l); ends.push_back(here(g) - 1); };
  if (bits) {
    auto* ci = new CaseInfo; ci->kind = st->op; ci->w = w; if (g.log) g.log->push_back(c); ci->e = lowerCtx(c, w, sg); emit(g, Op::Case, l).p = ci; size_t n = 0; bool allK = w <= 64 && st->op == T::kw_case;
    for (size_t i = 0; i < labs.size(); i++) { for (BX* b : labs[i]) { if (g.log && !b->isConst) g.log->push_back(b); Ex* e = lowerCtx(b, w, sg); bool k = b->isConst && w <= 64; V2 v{0, 0}; if (k) v = e->ev(nullptr); if (!k || v.b) allK = false; ci->it.push_back({e, v, k, here(g)}); n++; } if (st->cases[i].isDefault) ci->dflt = here(g); stmt(g, st->cases[i].body); jmp(); }
    if (!def) { ci->dflt = here(g); if (uq) emit(g, Op::UniqueFail, l).p = g.sc; } for (int j : ends) g.c->i[j].t = here(g);
    if (allK && n > 3) { if (w <= 12) { ci->dense.assign((size_t)1 << w, -1); for (auto& q : ci->it) if (!q.c.b && ci->dense[q.c.a] < 0) ci->dense[q.c.a] = q.target; for (int& d : ci->dense) if (d < 0) d = ci->dflt; } else { for (auto& q : ci->it) if (!q.c.b) ci->tab.emplace(q.c.a, q.target); ci->useTab = true; } } return; }
  if (!pure(c)) { Symbol* t = tempVar(g, c->ty); Ex* e = rd(g, c); Instr& i = emit(g, Op::InitSlot, l); i.t = (i32)t->slot; i.e = e; c = localRef(t, l); }
  vector<vector<int>> js(st->cases.size()); for (size_t i = 0; i < st->cases.size(); i++) { if (st->cases[i].isDefault) continue;
    if (st->inside) { BX* b = mk(BO::Inside, tyLogic, l, {c}); for (Expr* x : st->cases[i].labels) { if (x->k == EK::Range) { BX* lo = x->a[0]->k == EK::Dollar ? nullptr : bind(x->a[0], g.sc); BX* hi = x->a[1]->k == EK::Dollar ? nullptr : bind(x->a[1], g.sc); BX* q = lo ? binop(T::Ge, c, lo, l) : nullptr; if (hi) { BX* z = binop(T::Le, c, hi, l); q = q ? binop(T::AndAnd, q, z, l) : z; } if (!q) q = mkConst(Value::mkInt(1, 1), tyBit, l); b->k.push_back(q); } else { BX* v = bind(x, g.sc, c->ty); if (v->ty->array()) { BX* z = mk(BO::Inside, tyLogic, l, {c, v}); z->flag = true; b->k.push_back(z); } else b->k.push_back(binop(c->ty->bits() ? T::WildEq : T::EqEq, c, v, l)); } } Ex* e = rdBool(g, b); emit(g, Op::JT, l).e = e; js[i].push_back(here(g) - 1); }
    else for (BX* b : labs[i]) { BX* q = binop(T::CaseEq, c, b, l); if (q->isConst) { if (q->cv.isTrue()) { emit(g, Op::Jmp, l); js[i].push_back(here(g) - 1); } continue; } Ex* e = rdBool(g, q); emit(g, Op::JT, l).e = e; js[i].push_back(here(g) - 1); } }
  if (def) stmt(g, def); else if (uq) emit(g, Op::UniqueFail, l).p = g.sc; jmp();
  for (size_t i = 0; i < st->cases.size(); i++) { if (st->cases[i].isDefault) continue; for (int j : js[i]) g.c->i[j].t = here(g); stmt(g, st->cases[i].body); jmp(); } for (int j : ends) g.c->i[j].t = here(g); (void)defI;
}
void Elab::forkStmt(CodeGen& g, Stmt* st) {
  SrcLoc l = st->loc; if (st->op != T::kw_join_none && g.fn && !g.fn->isTask && !g.forkDepth) { err(l, "only fork...join_none is allowed in a function"); throw CompileError{}; } if (g.isFinal) { err(l, "fork is not allowed in a final block"); throw CompileError{}; } if (g.isComb) { err(l, "fork is not allowed in %s", tokName(g.kind)); throw CompileError{}; }
  Scope* s = g.sc; bool own = s->blocks.count(st) == 0 && s->fis.count(st->body.empty() ? nullptr : (const void*)st->body[0]); u32 start = (u32)here(g); (void)own;
  bool scoped = st->label || !st->items.empty() || !st->decls.empty(); bool fr = scoped && s->fi != g.fi; FrameInfo *sf = g.fi, *cf = curFi; if (fr) { emit(g, Op::PushFrame, l).p = s->fi; g.fi = curFi = s->fi; g.depth++; } if (scoped) blockDecls(g, s);
  auto* fk = new ForkInfo; fk->kind = st->op; if (st->op != T::kw_join_none) g.blocks = true; emit(g, Op::Fork, l).p = fk; int fi = here(g) - 1; size_t sd = g.depth; auto sl = g.loops; bool sb = g.blocks; FrameInfo* pf = g.fi;
  for (Stmt* b : st->body) { FrameInfo* bf = s->fis.count(b) ? s->fis[b] : nullptr; if (!bf) { bf = new FrameInfo; bf->up = pf; } fk->br.push_back({(u32)here(g), bf}); g.fi = curFi = bf; g.depth = 0; g.forkDepth++; stmt(g, b); emit(g, Op::ForkEnd, l); g.forkDepth--; }
  g.loops = sl; g.depth = sd; g.blocks = sb; g.fi = pf; curFi = pf; g.c->i[fi].t = here(g);
  if (fr) { emit(g, Op::PopFrame, l); g.depth--; } g.fi = sf; curFi = cf; if (scoped) { g.c->blocks.push_back({s, start, (u32)here(g), sf}); blockCode[s] = g.c; }
}
void Elab::foreachStmt(CodeGen& g, Stmt* st) {
  SrcLoc l = st->loc; Scope* s = g.sc; bool fr = s->fi && s->fi != g.fi; FrameInfo *sf = g.fi, *cf = curFi; BX* arr = bind(st->e, s->lex); vector<LoopCtx> lc; struct D { int top, ex; int step; }; if (fr) { emit(g, Op::PushFrame, l).p = s->fi; g.fi = curFi = s->fi; g.depth++; }
  if (!pure(arr)) { Symbol* t = tempVar(g, arr->ty); Ex* e = rd(g, arr); Instr& i = emit(g, Op::InitSlot, l); i.t = (i32)t->slot; i.e = e; arr = localRef(t, l); }
  size_t n = st->list.size(); bool any = false; for (Expr* v : st->list) any |= v != nullptr; if (!any) { if (fr) { emit(g, Op::PopFrame, l); g.fi = sf; curFi = cf; g.depth--; } return; }   // 변수가 하나도 없으면 돌지 않는다
  BX* cur = arr; g.loops.push_back({{}, {}, g.depth, g.forkDepth}); vector<std::pair<int, int>> ends;   // (조건 실패 점프, 증가 위치)
  std::function<void(size_t, BX*)> dim = [&](size_t k, BX* a) {
    if (k == n) { size_t lp = g.loops.size() - 1; stmt(g, st->s1); int c = here(g); for (int i : g.loops[lp].cont) g.c->i[i].t = c; g.loops[lp].cont.clear(); return; }
    Type* t = a->ty; Expr* v = st->list[k]; if (!v) { if (!t->array() && t->k != Type::PArray) { err(l, "too many loop variables in foreach"); throw CompileError{}; } if (k + 1 < n) { bool more = false; for (size_t q = k + 1; q < n; q++) if (st->list[q]) more = true; if (more) { Type* et = t->el; BX* z = mk(BO::LhsVal, et, l); if (et->k == Type::Fixed || et->k == Type::PArray) { dim(k + 1, z); return; } err(l, "a skipped foreach dimension must be followed by fixed-size dimensions"); throw CompileError{}; } } dim(n, a); return; }
    Symbol* y = s->syms[v->name]; y->state = 2; BX* iv = nullptr;
    if (t->k == Type::Assoc) {
      if (!t->key) { err(l, "foreach needs a typed index for associative arrays"); throw CompileError{}; } y->ty = t->key; iv = localRef(y, l); { Instr& i = emit(g, Op::InitSlot, l); i.t = (i32)y->slot; i.p = new Value(defVal(t->key)); }
      BX* f = mk(BO::Method, tyInt, l, {a, iv}); f->name = intern("first"); Ex* fe = lowerBool(f); emit(g, Op::JF, l).e = fe; int ex = here(g) - 1; int top = here(g); dim(k + 1, sel(a, iv, l)); BX* nx = mk(BO::Method, tyInt, l, {a, iv}); nx->name = intern("next"); Ex* ne = lowerBool(nx); Instr& i = emit(g, Op::JT, l); i.e = ne; i.t = top; g.c->i[ex].t = here(g); return; }
    y->ty = tyInt; iv = localRef(y, l); i64 L, R; BX* lim = nullptr;
    if (t->k == Type::Fixed || t->k == Type::PArray) { L = t->l; R = t->r; } else if (t->k == Type::Dyn || t->k == Type::Queue || t->k == Type::Str) { L = 0; R = 0; lim = mk(BO::Method, tyInt, l, {a}); lim->name = intern(t->k == Type::Str ? "len" : "size"); } else if (t->bits() && t->w > 1) { L = t->w - 1; R = 0; } else { err(l, "foreach needs an array"); throw CompileError{}; }
    bool up = L <= R; { Instr& i = emit(g, Op::InitSlot, l); i.t = (i32)y->slot; i.p = new Value(Value::mkInt(32, (u64)L)); } int top = here(g); BX* c = lim ? binop(T::Lt, iv, lim, l) : binop(up ? T::Le : T::Ge, iv, mkConst(Value::mkInt(32, (u64)R), tyInt, l), l); if (g.log && lim) g.log->push_back(lim); Ex* ce = lowerBool(c); emit(g, Op::JF, l).e = ce; int ex = here(g) - 1;
    BX* sub = a; if (k + 1 < n) sub = a->op == BO::LhsVal && !a->aux ? mk(BO::LhsVal, t->el, l) : sel(a, iv, l); dim(k + 1, sub); BX* nv = binop(up ? T::Plus : T::Minus, iv, mkConst(Value::mkInt(32, 1), tyInt, l), l); assignBX(g, iv, assignConv(nv, tyInt, l), l); emit(g, Op::Jmp, l).t = top; g.c->i[ex].t = here(g); };
  (void)cur; dim(0, arr); for (int i : g.loops.back().brk) g.c->i[i].t = here(g); g.loops.pop_back(); if (fr) { emit(g, Op::PopFrame, l); g.fi = sf; curFi = cf; g.depth--; }
}
void Elab::taskCall(CodeGen& g, BX* c, SrcLoc l) {
  if (g.fn && !g.fn->isTask && !g.forkDepth) { err(l, "a function cannot call task '%s'", c->fn->name->c_str()); throw CompileError{}; } if (g.isFinal) { err(l, "a final block cannot call a task"); throw CompileError{}; }
  if (g.log) for (size_t i = c->flag ? 1 : 0; i < c->k.size(); i++) { Dir d = c->fn->args[i - (c->flag ? 1 : 0)].dir; if (d != Dir::Out) g.log->push_back(c->k[i]); }
  if (!c->fn->compiled || c->fn->compiling || c->fn->code == nullptr) g.blocks = true; else g.blocks = true; CallEx* e = (CallEx*)lowerCall(c); emit(g, Op::Call, l).p = e; emit(g, Op::CallRet, l).p = e;
}
void Elab::callStmt(CodeGen& g, Expr* e, bool isVoid) {
  SrcLoc l = e->loc;
  if (e->k == EK::Cast) { if (e->a[0]->k == EK::SysCall) { BX* b = bindSys(e->a[0], g.sc); if (g.log) g.log->push_back(b); emit(g, Op::Eval, l).e = lower(b); return; } callStmt(g, e->a[0], true); return; }
  if (e->k == EK::SysCall) { sysTask(g, e); return; }
  if (e->k == EK::IncDec) { BX* b = bind(e, g.sc); checkLhs(b->k[0], false, g, l); if (pure(b->k[0])) assignBX(g, b->k[0], b->k[1], l); else emit(g, Op::Eval, l).e = lower(b); return; }
  BX* b = e->k == EK::Call ? bind(e, g.sc) : plain(nameRef(e, g.sc), g.sc, e);
  if (b->op == BO::Null && b->ty->k == Type::Void) return;   // 기반 생성자가 없는 super.new
  if (b->op == BO::ModR && b->sym && (b->sym->k == Symbol::Property || b->sym->k == Symbol::Sequence)) { err(l, "'%s' cannot be called", b->sym->name->c_str()); throw CompileError{}; }
  if (b->op == BO::Call && b->fn->isTask) { if (isVoid) { err(l, "a void cast cannot be used with task '%s'", b->fn->name->c_str()); throw CompileError{}; } taskCall(g, b, l); return; }
  if (b->op != BO::Call && b->op != BO::Method && b->op != BO::Sys && b->op != BO::Randomize && b->op != BO::AssignE) { err(l, "expression is not a statement"); throw CompileError{}; }
  if (b->op == BO::Call && !isVoid && b->ty->k != Type::Void && !b->fn->isCtor && opt.gen < 2006) { err(l, "function '%s' cannot be called as a statement", b->fn->name->c_str()); throw CompileError{}; }
  if (isVoid && b->ty->k == Type::Void) { err(l, "a void cast needs a function that returns a value"); throw CompileError{}; }
  if (g.log) for (size_t i = b->flag ? 1 : 0; i < b->k.size(); i++) if (b->op != BO::Call || b->fn->args[i - (b->flag ? 1 : 0)].dir != Dir::Out) g.log->push_back(b->k[i]);
  if (g.log && b->op == BO::Call) g.log->push_back(b);
  emit(g, Op::Eval, l).e = lower(b);
}

// ---------------------------------------------------------------- 프로세스와 함수
Code* Elab::genProcess(Scope* s, Stmt* st, const char* kind, bool comb) {
  Code* c = new Code; c->scope = s; c->name = kind; FrameInfo* fi = s->fis.count(st) ? s->fis[st] : new FrameInfo; c->fi = fi; CodeGen g{}; g.c = c; g.sc = s; g.fi = fi; FrameInfo* sf = curFi; curFi = fi; string k = kind; g.kind = k == "always_comb" ? T::kw_always_comb : k == "always_latch" ? T::kw_always_latch : k == "always_ff" ? T::kw_always_ff : T::kw_always;
  if (k == "initial" || k == "final") { g.isFinal = k == "final"; stmt(g, st); emit(g, Op::End, st->loc); }
  else if (comb) { g.isComb = true; RWLog rw; g.log = &rw.r; g.rw = &rw; stmt(g, st); g.log = nullptr; g.rw = nullptr; rw.spans = {{0, rw.r.size(), 0, rw.w.size()}}; depFn = true; EvCtl* e = levelCtl(rw.r, st->loc, &rw); depFn = false; emit(g, Op::WaitEv, st->loc).p = e; emit(g, Op::Jmp, st->loc).t = 0; }
  else { stmt(g, st); emit(g, Op::Jmp, st->loc).t = 0; if (!g.blocks && !diag.errors) { bool ctl = false; for (auto& i : c->i) if (i.op == Op::Sys || i.op == Op::Call) ctl = true; if (!ctl) err(st->loc, "always block has no delay or event control and would never stop"); else warnAt(st->loc, "always block has no delay or event control"); }
    if (k == "always_ff" && st->k != SK::EventCtl) err(st->loc, "always_ff needs exactly one event control"); }
  curFi = sf; return c;
}
void Elab::checkExtern(FuncInfo* f) {   // 클래스 밖 정의는 원형과 같아야 한다 (8.24)
  FuncDecl* d = f->decl->extDef; Scope* s = f->body; auto same = [](const Type* a, const Type* b) { return tyEquiv(a, b) && (!a->bits() || a->sg == b->sg); };
  for (size_t i = 0; i < d->ports.size() && i < f->args.size(); i++) { VarDecl* v = d->ports[i]; Type* t = typeDims(type(v->type, s), v->dims, s, false); if (!same(t, f->args[i].ty)) err(v->loc, "the type of argument '%s' differs from the extern prototype (%s)", v->name->c_str(), locStr(f->decl->loc).c_str()); }
  if (!f->isTask && !f->isCtor) { Type* t = d->ret ? type(d->ret, s, true) : tyVoid; if (!same(t, f->ret)) err(d->loc, "the return type of '%s' differs from the extern prototype (%s)", f->name->c_str(), locStr(f->decl->loc).c_str()); }
}
FuncInfo* Elab::sig(FuncInfo* f) {
  if (f->sigDone) return f; f->sigDone = true; if (!f->decl) return f; FuncDecl* d = f->decl; Scope* ps = f->scope;
  Scope* s = mkScope(Scope::Func, f->name, ps, ps, d->loc); s->fn = f; s->automatic_ = f->automatic_; s->cls = nullptr; FrameInfo* fi = new FrameInfo; f->fi = fi; s->fi = fi; f->body = s; f->isCtor = f->isCtor || *f->name == "new"; vector<BX*> sd; sd.swap(dollar); int sc = constOnly; constOnly = 0;
  for (Item* it : d->items) if (it->k == IK::Import || it->k == IK::Typedef) declareItem(s, it);
  if (!f->isTask) { f->ret = d->ret ? type(d->ret, s, true) : tyVoid; if (f->isCtor) f->ret = tyVoid; }   // 반환 범위에서는 아직 인자 이름이 보이지 않는다
  for (VarDecl* v : d->ports) {
    enumsIn(s, v->type); Type* t = typeDims(type(v->type, s), v->dims, s, false); VarDecl* vd = v; int body = 0; for (Item* it : d->items) if (it->k == IK::Var && it->var->name == v->name && !it->var->isParam) {
      if (v->typeGiven || body++) { err(it->loc, "'%s' is already declared in this scope (%s)", v->name->c_str(), locStr(v->loc).c_str()); continue; }
      Type* bt = type(it->var->type, s); portRange(v->loc, v->name, v->type, t, it->var->type, bt); if (v->type->sign == 1 && bt->bits() && !bt->sg && bt->k != Type::Enum && bt->k != Type::PStruct) { bt = new Type(*bt); bt->sg = true; } t = typeDims(bt, it->var->dims, s, false); }
    bool ref = v->dir == Dir::Ref || v->dir == Dir::ConstRef; if (ref && !f->automatic_ && !f->isStatic) err(v->loc, "ref arguments are only allowed in automatic functions and tasks");
    Symbol* y = declare(s, f->automatic_ || ref ? Symbol::Local : Symbol::Var, v->name, v->loc); y->vd = nullptr; y->ty = t; y->state = 2; y->isConst = v->dir == Dir::ConstRef; y->isRef = ref; y->dir = v->dir; if (y->k == Symbol::Local) { y->fi = fi; y->slot = fi->n; } else { Signal* g = new Signal; g->ty = t; g->sym = y; g->v = defVal(t); y->sig = g; } fi->n++; (void)vd;
    f->args.push_back({v->name, t, v->dir, y, v->init}); }
  if (f->ret && f->ret->k != Type::Void) { Symbol* y = new Symbol; y->k = f->automatic_ ? Symbol::Local : Symbol::Var; y->name = f->name; y->loc = d->loc; y->sc = s; y->ty = f->ret; y->state = 2; if (y->k == Symbol::Local) { y->fi = fi; y->slot = fi->n; } else { Signal* g = new Signal; g->ty = f->ret; g->sym = y; g->v = defVal(f->ret); y->sig = g; } fi->n++; f->retSym = y; auto o = s->syms.find(f->name); if (o == s->syms.end()) s->syms[f->name] = y; else err(o->second->loc, "'%s' is already declared as the return variable of the function", f->name->c_str()); }
  if (d->extDef) checkExtern(f);
  constOnly = sc; sd.swap(dollar); return f;
}
void Elab::fnDecls(FuncInfo* f) {   // 본문의 지역 선언과 안쪽 블록. 계층 이름으로 먼저 찾을 수도 있어 코드 생성과 분리했다
  sig(f); Scope* s = f->body; if (!s || s->codeKey) return; FuncDecl* d = f->decl; s->codeKey = f;
  for (Item* it : d->items) { if (it->k == IK::Import || it->k == IK::Typedef) continue; if (it->k == IK::Var && !it->var->isParam) { bool port = false; for (auto& a : f->args) if (a.name == it->var->name) port = true; if (port) continue; if (f->retSym && it->var->name == f->name) { err(it->loc, "'%s' is already declared as the return variable of the function", f->name->c_str()); continue; } declLocal(s, it->var, f->automatic_, f->fi); } else declareItem(s, it); }
  for (Stmt* b : d->body) blockScopes(s, b, f->automatic_, f->fi);
}
void Elab::need(FuncInfo* f) { if (!f->compiled && !f->inFlight && f->decl) { f->inFlight = true; if (running) compileFn(f); else fnQueue.push_back(f); } }
void Elab::compileFn(FuncInfo* f) {
  if (f->compiled || f->compiling) return; f->compiling = true; sig(f); FuncDecl* d = f->decl; Scope* s = f->body;
  if (d->dpi) { bindDpi(f); f->compiling = false; f->compiled = true; return; }
  if (d->isPure || (d->proto && !d->dpiExport)) { if (!d->isPure && !d->isExtern) {} else if (d->isExtern && f->cls) err(d->loc, "extern method '%s' has no body", f->name->c_str()); f->compiling = false; f->compiled = true; return; }
  Code* c = new Code; c->fi = f->fi; c->scope = s; c->name = *f->name; f->code = c; CodeGen g{}; g.c = c; g.sc = s; g.fi = f->fi; g.fn = f; FrameInfo* sf = curFi; curFi = f->fi; vector<BX*> sd; sd.swap(dollar); int sc = constOnly; constOnly = 0; bool sr = running; WithInfo* w = nullptr; (void)w; f->reads.clear(); g.log = &f->reads;
  fnDecls(f);
  if (f->retSym && f->automatic_) { Instr& i = emit(g, Op::InitSlot, d->loc); i.t = (i32)f->retSym->slot; i.p = new Value(defVal(f->ret)); i.fl = f->ret->aggr() || f->ret->k == Type::Event; i.e2 = (Ex*)f->ret; }
  for (auto& a : f->args) if (f->automatic_ && a.dir == Dir::Out) { Instr& i = emit(g, Op::InitSlot, d->loc); i.t = (i32)a.sym->slot; i.p = new Value(defVal(a.ty)); i.fl = a.ty->aggr() || a.ty->k == Type::Event; i.e2 = (Ex*)a.ty; }
  if (f->isCtor && f->cls) ctorPrologue(g, f); blockDecls(g, s);
  { size_t from = 0; const vector<Stmt*>& b = d->body; if (f->isCtor && f->cls && !b.empty() && isSuperNew(b[0])) from = 1; for (size_t i = from; i < b.size(); i++) { if (isSuperNew(b[i])) err(b[i]->loc, "super.new() must be the first statement of the constructor"); stmt(g, b[i]); } }
  for (int r : g.rets) c->i[r].t = here(g); emit(g, Op::Ret, d->loc); c->blocks.push_back({s, 0, (u32)here(g) - 1, f->fi}); blockCode[s] = c;
  std::function<void(Scope*)> stat = [&](Scope* q) { for (size_t i = 0; i < q->order.size(); i++) { Symbol* y = q->order[i]; if (y->k == Symbol::Var || y->k == Symbol::Net) { resolve(y); if (y->vd && y->vd->init) { if (running) { Value v; lower(assignConv(bind(y->vd->init, q, y->ty), y->ty, y->loc))->evv(nullptr, v); y->sig->v = v; } else inits.push_back({y, q}); } } } for (Scope* k : q->kids) if (k->k != Scope::Class) stat(k); }; stat(s);
  curFi = sf; constOnly = sc; sd.swap(dollar); running = sr; f->compiling = false; f->compiled = true;
}
static bool waitsFirst(Code* c) {   // 값 변화(에지 아님)를 기다리는 것으로 시작하는 always인지
  if (c->i.empty() || c->i[0].op != Op::WaitEv) return false; auto* e = (EvCtl*)c->i[0].p; if (!e->isStatic) return false; for (auto* it : e->items) if (it->edge || it->isEvent) return false; return true;
}
static Scope* initScope(Scope* s) { while (s && (s->k == Scope::Block || s->k == Scope::Func || s->k == Scope::ClockingB)) s = s->parent; return s; }
void Elab::bindBodies(Scope* s) {   // 프로세스는 generate 블록, 하위 인스턴스, 자신의 순서로 시작한다
  vector<ProcDef> before; before.swap(procs); if (opt.gen <= 2005) for (auto& i : inits) if (initScope(i.sc) == s) { procs.push_back({nullptr, s, T::kw_var, s->loc}); break; }
  for (size_t i = 0; i < s->work.size(); i++) { Item* it = s->work[i]; try { switch (it->k) {
    case IK::Initial: procs.push_back({genProcess(s, it->body, "initial", false), s, T::kw_initial, it->loc}); break;
    case IK::Final: procs.push_back({genProcess(s, it->body, "final", false), s, T::kw_final, it->loc}); break;
    case IK::Always: { bool comb = it->kw == T::kw_always_comb || it->kw == T::kw_always_latch; if (s->k == Scope::Program || s->isProgram) err(it->loc, "always blocks are not allowed in a program"); Code* c = genProcess(s, it->body, tokName(it->kw), comb); procs.push_back({c, s, it->kw, it->loc, !comb && waitsFirst(c)}); break; }
    case IK::ContAssign: for (auto& [l, r] : it->assigns) { implicitNets(l, s); BX* lb = l->k == EK::Pattern ? bindLvPattern(l, s, bind(r, s)->ty) : bind(l, s); if (!isLv(lb)) { err(it->loc, "invalid target of a continuous assignment"); continue; } BX* rb = bind(r, s, lb->ty); if (lb->op != BO::Stream) rb = assignConv(rb, lb->ty, it->loc, "continuous assignment"); contAssign(s, lb, rb, it->delay, it->str0, it->str1, it->loc); } break;
    case IK::Gate: gate(s, it); break;
    case IK::Inst: { ModuleDecl* m = findModule(it->name, it->loc, s); if (m && m->kind == ModuleDecl::Primitive) for (auto& d : it->insts) udpInst(s, m, it, d); break; }
    case IK::Alias: { BX* a = bind(it->list[0], s); for (size_t k = 1; k < it->list.size(); k++) tran(s, a, bind(it->list[k], s), nullptr, T::kw_tran, it->loc); break; }
    case IK::Assert: if (opt.assertions) bindAssert(s, it); break;
    case IK::Clocking: break;
    case IK::Specify: bindSpecify(s, it); break;
    case IK::Attr: { std::function<void(Expr*)> chk = [&](Expr* e) { if (!e) return; if (e->k == EK::Ident) { Symbol* y = find(s, e->name, false); if (y && (y->k == Symbol::Var || y->k == Symbol::Net)) err(e->loc, "attribute value must be constant but uses '%s'", e->name->c_str()); } for (Expr* x : e->a) chk(x); }; for (Expr* e : it->list) chk(e); break; }
    default: break; } } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; if (!diag.errors) throw; } }
  for (Symbol* y : s->order) if (y->k == Symbol::Net && y->vd) { VarDecl* v = y->vd2 && y->vd2->init ? y->vd2 : y->vd; if (!v->init || (y->isPort && y->dir == Dir::In)) continue; try { BX* l = symRef(y, y->loc, s); contAssign(s, l, assignConv(bind(v->init, s, y->ty), y->ty, y->loc, "net initialization"), v->netDelay, v->str0, v->str1, y->loc); } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; } }
  vector<ProcDef> mine; mine.swap(procs); procs.swap(before); vector<Scope*> gens, sub; for (Scope* c : s->kids) if (c->k != Scope::Func && c->k != Scope::Class && c->k != Scope::Block && c->k != Scope::ClockingB) (c->k == Scope::GenBlk ? gens : sub).push_back(c);
  for (size_t i = 0, j; i < sub.size(); i = j) { for (j = i + 1; j < sub.size() && sub[j]->inst == sub[i]->inst; j++) {} std::stable_sort(sub.begin() + (long)i, sub.begin() + (long)j, [](Scope* a, Scope* b) { return a->arrIdx < b->arrIdx; }); }   // 인스턴스 배열은 번호가 작은 것부터
  for (Scope* c : gens) bindBodies(c); for (Scope* c : sub) bindBodies(c);
  procs.insert(procs.end(), mine.begin(), mine.end());
}
Code* Elab::initCode(Scope* only) {   // 변수 초기값 대입. only: Verilog-2005에서 이 스코프의 초기값만(initial처럼 이벤트를 낸다)
  std::unordered_set<Scope*> own; if (!only) for (auto& p : procs) if (p.kind == T::kw_var) own.insert(p.sc);
  Code* c = new Code; c->name = "init"; c->fi = new FrameInfo; c->scope = unit; CodeGen g{}; g.c = c; g.sc = unit; g.fi = c->fi; curFi = c->fi;
  for (size_t i = 0; i < inits.size(); i++) { auto& [y, s] = inits[i]; if (only ? initScope(s) != only : own.count(initScope(s)) > 0) continue; struct K { bool &r, o; ~K() { r = o; } } keep{noThis, noThis}; noThis = y->k == Symbol::Prop; try { g.sc = s; VarDecl* v = y->vd2 && y->vd2->init ? y->vd2 : y->vd; BX* l = mk(BO::Sig, y->ty, y->loc); l->sig = y->sig; l->sym = y; BX* r = assignConv(opt.gen <= 2005 ? bindC(v->init, s, y->ty) : bind(v->init, s, y->ty), y->ty, y->loc, "initialization"); if (opt.gen <= 2005 && !r->isConst) { err(v->init->loc, "the initial value of '%s' must be constant before SystemVerilog", y->name->c_str()); continue; } assignBX(g, l, r, y->loc); } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; } }
  emit(g, Op::End, {}); return c;
}
