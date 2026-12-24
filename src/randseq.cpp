// randsequence (18.17). 생성 규칙 하나가 서브루틴 하나이고, 자기 프레임을 갖는다(재귀 가능).
// 프레임의 0번 칸은 RsLink(부른 프레임과 돌아갈 곳)다. 프레임 사슬에만 상태가 있어 disable이 그대로 동작한다.
#include "sys.h"
#include "parser.h"
#include <cmath>
using namespace ast;

struct RsDef { RsProduction* p; Scope* sc; FrameInfo* fi; u32 pc = 0; i32 ret = -1; Type* ty = nullptr; vector<Symbol*> args; };
struct RsCall { RsDef* d; struct A { u32 slot; Ex* e; }; vector<A> args; i32 dst = -1, ix = -1; };   // dst: 반환값을 받을 부른 쪽 칸
struct RsJoin : Obj { struct Kid { Frame* f; u32 pc; i32 len; }; vector<Kid> kid; double deg = 0.5; int cur = -1; ~RsJoin() { for (auto& k : kid) release(k.f); } };
struct RsLink : Obj { Frame* f = nullptr; u32 pc = 0, depth = 0; const RsCall* c = nullptr; RsJoin* join = nullptr; ~RsLink() { release(f); } };   // join: 섞이는 중이면 항목 하나마다 돌아간다
struct RsKids { vector<RsCall*> k; Ex* deg = nullptr; u32 slot; };
struct RsCtx {   // 코드를 만드는 동안의 상태
  std::unordered_map<Atom, RsDef*> defs; RsDef* cur = nullptr; size_t depth; int fork; vector<int> brk, rets; std::unordered_map<const RsProd*, int> ix; Scope* sc;
};
enum : u8 { RS_TOP, RS_CALL, RS_RET, RS_NEXT, RS_JOIN, RS_BREAK };

static bool rsVoid(const RsProduction& p) { return !p.ret || (p.ret->k == TypeSpec::Builtin && p.ret->kw == T::kw_void); }
static void rsWalk(const vector<RsProd*>& v, const std::function<void(RsProd*)>& f) { for (RsProd* q : v) { f(q); rsWalk(q->sub, f); } }
void rsCodes(const Stmt* st, const std::function<void(Stmt*)>& f) {   // 코드 블록을 차례로 준다
  for (auto& p : ((RandSeq*)st->aux)->prods) for (auto& r : p.rules) { rsWalk(r.prods, [&](RsProd* q) { if (q->code) f(q->code); }); if (r.code) f(r.code); }
}

// ---------------------------------------------------------------- 실행
static Frame* rsEnter(const RsCall* c, Frame* f, Frame* up) {   // f의 소유권은 호출자가 정한다
  Frame* n = newFrame(c->d->fi, up, nullptr); auto* k = new RsLink; k->otype = OT_OTHER; k->c = c; n->s[0] = Value::mkObj(k);
  for (auto& a : c->args) { if (a.e->w && a.e->w <= 64) setInt(n->s[a.slot], a.e->w, a.e->ev(f)); else { Value v; a.e->evv(f, v); n->s[a.slot] = std::move(v); } } return n;
}
static RsLink* rsLink(Frame* f) { return (RsLink*)f->s[0].o; }
u32 rsOp(const Instr& i, Frame*& f, u32 pc) {
  switch (i.fl) {
    case RS_TOP: case RS_CALL: {
      auto* c = (const RsCall*)i.p; Frame* n = rsEnter(c, f, i.fl == RS_TOP ? f : f->up); RsLink* k = rsLink(n); k->f = f; k->pc = pc; k->depth = i.fl == RS_TOP ? 0 : rsLink(f)->depth + 1;
      if (k->depth > 100000) rtFatal("randsequence production '%s' recursion is too deep", c->d->p->name->c_str()); f = n; return c->d->pc; }
    case RS_RET: {
      RsLink* k = rsLink(f); Frame* o = k->f; k->f = nullptr; const RsCall* c = k->c; u32 back = k->pc;
      if (c->dst >= 0) { Value& t = o->s[c->dst]; if (c->ix < 0) t = std::move(f->s[c->d->ret]); else t.g->v[(size_t)c->ix] = std::move(f->s[c->d->ret]); } release(f); f = o; return back; }
    case RS_NEXT: {   // i.t: 이 규칙에 남은 항목 수
      RsLink* k = rsLink(f); RsJoin* j = k->join; if (!j) return pc; Frame* o = k->f; k->f = nullptr; auto& me = j->kid[(size_t)j->cur]; me.f = f; me.pc = pc; me.len = i.t; j->cur = -1; f = o; return k->pc; }
    case RS_JOIN: {
      auto* q = (const RsKids*)i.p; Value& sv = f->s[q->slot];
      if (sv.k != VK::Obj || !sv.o) { auto* j = new RsJoin; j->otype = OT_OTHER; sv = Value::mkObj(j); if (q->deg) j->deg = q->deg->evr(f); if (!(j->deg >= 0 && j->deg <= 1)) { rtError(i.loc, "the rand join expression must be between 0.0 and 1.0 (got %g)", j->deg); j->deg = 0.5; } for (RsCall* c : q->k) { Frame* n = rsEnter(c, f, f->up); rsLink(n)->join = j; rsLink(n)->depth = rsLink(f)->depth + 1; j->kid.push_back({n, c->d->pc, -1}); } }
      auto* j = (RsJoin*)sv.o; if (j->cur >= 0) { j->kid.erase(j->kid.begin() + j->cur); j->cur = -1; }   // 방금 돌던 것이 끝났다
      if (j->kid.empty()) { sv.clear(); return pc; }
      size_t n = j->kid.size(), pick = n; for (size_t a = 0; a < n; a++) if (j->kid[a].len < 0) { pick = a; break; }   // 먼저 모두 규칙을 고르게 한다
      if (pick == n) {   // 0.0이면 짧은 것, 1.0이면 긴 것이 먼저다. 그 사이는 길이의 거듭제곱에 비례한다
        vector<double> w(n); double sum = 0; if (j->deg == 0 || j->deg == 1) { int best = j->kid[0].len; for (auto& k : j->kid) best = j->deg == 0 ? std::min(best, k.len) : std::max(best, k.len); for (size_t a = 0; a < n; a++) w[a] = j->kid[a].len == best; }
        else { double p = std::tan((j->deg - 0.5) * M_PI); for (size_t a = 0; a < n; a++) w[a] = std::pow((double)std::max(1, j->kid[a].len), p); }
        for (double x : w) sum += x; double r = rtRandom() / 4294967296.0 * sum; for (pick = 0; pick + 1 < n; pick++) { if (r < w[pick]) break; r -= w[pick]; } while (pick && !(w[pick] > 0)) pick--; }
      auto& k = j->kid[pick]; Frame* c = k.f; k.f = nullptr; j->cur = (int)pick; RsLink* l = rsLink(c); l->f = f; l->pc = pc - 1; f = c; return k.pc; }
    default: {   // RS_BREAK: randsequence 전체를 끝낸다
      Frame* u = f->up; retain(u); while (f != u) { RsLink* k = rsLink(f); Frame* o = k->f; k->f = nullptr; release(f); f = o; } release(u); return (u32)i.t; }
  }
}

// ---------------------------------------------------------------- 코드 생성
void Elab::rsScopes(Scope* s, Stmt* st, FrameInfo* fi) {
  auto* rs = (RandSeq*)st->aux; std::unordered_map<Atom, RsProduction*> by;
  auto sub = [&](Scope* p, const void* key, FrameInfo* f) { Scope* c = mkScope(Scope::Block, intern("unnamed$$" + std::to_string(p->genCount++)), p, p, st->loc); c->automatic_ = true; c->fi = f; c->fn = s->fn; c->cls = nullptr; s->blocks[(const Stmt*)key] = c; return c; };
  for (auto& p : rs->prods) if (!by.emplace(p.name, &p).second) err(p.loc, "production '%s' is already defined (%s)", p.name->c_str(), locStr(by[p.name]->loc).c_str());
  for (auto& p : rs->prods) {
    auto* pf = new FrameInfo; pf->up = fi; pf->n = 1; Scope* ps = sub(s, &p, pf); for (VarDecl* v : p.ports) declLocal(ps, v, true, pf);
    for (auto& r : p.rules) {   // 값을 돌려주는 규칙의 이름은 변수로 보인다. 여러 번 나오면 [1:n] 배열이다 (18.17.7)
      Scope* q = sub(ps, &r, pf); std::map<Atom, int> cnt; vector<RsProd*> first; rsWalk(r.prods, [&](RsProd* x) { if (x->k != RsProd::Name) return; auto it = by.find(x->name); if (it != by.end() && !rsVoid(*it->second) && !cnt[x->name]++) first.push_back(x); });
      auto num = [&](int n) { Expr* e = new Expr; e->k = EK::Number; e->loc = p.loc; e->name = intern(std::to_string(n)); return e; };
      for (RsProd* x : first) { auto* v = new VarDecl; v->name = x->name; v->loc = p.loc; v->type = by[x->name]->ret; if (cnt[x->name] > 1) { Dim d; d.l = num(1); d.r = num(cnt[x->name]); v->dims.push_back(d); } declLocal(q, v, true, pf); }
      rsWalk(r.prods, [&](RsProd* x) { blockScopes(q, x->code, true, pf); }); blockScopes(q, r.code, true, pf); } }
}
static RsCall* rsBind(Elab& el, CodeGen& g, RsCtx& c, RsProd* q, Atom name, SrcLoc l) {   // 인수를 묶는다
  auto it = c.defs.find(name); if (it == c.defs.end()) { el.err(l, "production '%s' is not defined", name->c_str()); throw CompileError{}; }
  RsDef* d = it->second; auto* r = new RsCall; r->d = d; Expr* call = q ? q->call : nullptr; size_t n = call ? call->a.size() - 1 : 0; if (n == 1 && !call->a[1] && d->args.empty()) n = 0; vector<Expr*> given(d->args.size());
  if (n > given.size()) { el.err(l, "too many arguments for production '%s' (%zu given, %zu expected)", name->c_str(), n, given.size()); throw CompileError{}; }
  for (size_t i = 0; i < n; i++) { size_t k = i; if (Atom an = i < call->argNames.size() ? call->argNames[i] : nullptr) { k = given.size(); for (size_t j = 0; j < given.size(); j++) if (d->args[j]->name == an) k = j; if (k == given.size()) { el.err(l, "production '%s' has no argument '%s'", name->c_str(), an->c_str()); throw CompileError{}; } if (given[k]) el.err(l, "argument '%s' is given twice", an->c_str()); } given[k] = call->a[1 + i]; }
  for (size_t i = 0; i < given.size(); i++) { Symbol* y = d->args[i]; Expr* x = given[i]; Scope* xs = g.sc; if (!x) { x = y->vd->init; xs = c.sc; } if (!x) { el.err(l, "argument '%s' of production '%s' is missing", y->name->c_str(), name->c_str()); throw CompileError{}; } r->args.push_back({(u32)y->slot, el.rd(g, el.assignConv(el.bind(x, xs, y->ty), y->ty, l, "argument"))}); }
  if (q && d->ty) { Symbol* y = g.sc->syms.at(name); el.resolve(y); r->dst = (i32)y->slot; if (y->ty->k == Type::Fixed && y->vd->dims.size()) r->ix = c.ix.at(q); } return r;
}
void Elab::rsItem(CodeGen& g, Stmt* st) { auto* q = (RsProd*)st->aux; RsCall* c = rsBind(*this, g, *g.rs, q, q->name, q->loc); Instr& i = emit(g, Op::RandSeq, q->loc); i.fl = RS_CALL; i.p = c; }
bool Elab::rsJump(CodeGen& g, Stmt* st) {   // 코드 블록의 break는 randsequence를, return은 지금 생성 규칙을 끝낸다 (18.17.6)
  if (!g.rs || g.rs->fork != g.forkDepth) return false; RsCtx& c = *g.rs; SrcLoc l = st->loc;
  if (st->k == SK::Break) { popTo(g, c.depth); emit(g, Op::RandSeq, l).fl = RS_BREAK; c.brk.push_back(here(g) - 1); return true; }
  if (st->e) { if (!c.cur->ty) { err(l, "production '%s' does not return a value", c.cur->p->name->c_str()); throw CompileError{}; } Symbol y; y.k = Symbol::Local; y.name = c.cur->p->name; y.ty = c.cur->ty; y.state = 2; y.fi = c.cur->fi; y.slot = (u32)c.cur->ret; y.sc = g.sc; auto* p = new Symbol(y); assignBX(g, localRef(p, l), assignConv(bind(st->e, g.sc, y.ty), y.ty, l, "return value"), l); }
  else if (c.cur->ty) { err(l, "'return' needs a value"); throw CompileError{}; }
  popTo(g, c.depth); emit(g, Op::Jmp, l); c.rets.push_back(here(g) - 1); return true;
}
void Elab::randSeq(CodeGen& g, Stmt* st) {
  auto* rs = (RandSeq*)st->aux; SrcLoc l = st->loc; if (rs->prods.empty()) { err(l, "randsequence has no productions"); throw CompileError{}; }
  RsCtx c; c.depth = g.depth + 1; c.fork = g.forkDepth; c.sc = g.sc; vector<BX*> log; vector<RsDef*> ds;
  for (auto& p : rs->prods) {
    auto* d = new RsDef{&p, g.sc->blocks.at((const Stmt*)&p), nullptr}; d->fi = d->sc->fi; if (!rsVoid(p)) { d->ty = type(p.ret, g.sc); d->ret = (i32)d->fi->n++; }
    for (VarDecl* v : p.ports) { Symbol* y = d->sc->syms.at(v->name); resolve(y); if (v->dir != Dir::In && v->dir != Dir::None) { err(v->loc, "only input arguments are supported for a production"); throw CompileError{}; } d->args.push_back(y); } c.defs.emplace(p.name, d); ds.push_back(d); }
  { RsCall* top = rsBind(*this, g, c, nullptr, rs->top ? rs->top : rs->prods[0].name, l); Instr& i = emit(g, Op::RandSeq, l); i.fl = RS_TOP; i.p = top; } emit(g, Op::Jmp, l); int out = here(g) - 1;
  struct Save { CodeGen& g; Elab& e; vector<LoopCtx> lp; RsCtx* rs; FrameInfo *fi, *cf; Scope* sc; size_t dep; vector<BX*>* lg; ~Save() { g.loops = lp; g.rs = rs; g.fi = fi; e.curFi = cf; g.sc = sc; g.depth = dep; g.log = lg; } };
  { Save sv{g, *this, g.loops, g.rs, g.fi, curFi, g.sc, g.depth, g.log}; g.loops.clear(); g.rs = &c; g.depth = c.depth; if (g.log) g.log = &log;
    for (RsDef* d : ds) {
      RsProduction& p = *d->p; c.cur = d; d->pc = (u32)here(g); g.fi = curFi = d->fi; c.rets.clear();
      auto item = [&](SK k, SrcLoc at) { Stmt* s = new Stmt; s->k = k; s->loc = at; return s; }; auto jmpEnd = [&] { emit(g, Op::Jmp, p.loc); c.rets.push_back(here(g) - 1); };
      if (d->ty) { Instr& i = emit(g, Op::InitSlot, p.loc); i.t = d->ret; i.p = new Value(defVal(d->ty)); i.fl = d->ty->k == Type::Event || d->ty->aggr(); i.e2 = (Ex*)d->ty; }
      CaseInfo* ci = nullptr; g.sc = d->sc;
      if (p.rules.size() > 1 || p.rules[0].weight) {
        auto* e = new RandCaseEx; e->w = 32; for (auto& r : p.rules) { BX* w = r.weight ? bind(r.weight, g.sc) : mkConst(Value::mkInt(32, 1), tyInt, p.loc); if (!w->ty->bits()) { err(p.loc, "a production weight must be an integer"); w = mkConst(Value::mkInt(32, 1), tyInt, p.loc); } e->k.push_back(rd(g, conv(w, tyBits(64, false, false), p.loc))); }
        u32 slot = g.fi->n++; Instr& i = emit(g, Op::InitSlot, p.loc); i.t = (i32)slot; i.e = e; ci = new CaseInfo; ci->kind = T::kw_case; ci->w = 32; Ex* se = new Loc0Ex(slot); se->w = 32; ci->e = se; emit(g, Op::Case, p.loc).p = ci; }
      for (size_t ri = 0; ri < p.rules.size(); ri++) {
        RsRule& r = p.rules[ri]; if (ci) ci->it.push_back({nullptr, {ri, 0}, true, here(g)}); g.sc = c.sc->blocks.at((const Stmt*)&r); blockDecls(g, g.sc);
        std::map<Atom, int> cnt; rsWalk(r.prods, [&](RsProd* q) { if (q->k == RsProd::Name) c.ix[q] = cnt[q->name]++; });
        auto next = [&](int n) { Instr& i = emit(g, Op::RandSeq, p.loc); i.fl = RS_NEXT; i.t = n; };
        if (r.randJoin) {
          next(1); auto* k = new RsKids; k->slot = g.fi->n++; if (r.joinExpr) k->deg = rd(g, assignConv(bind(r.joinExpr, g.sc), tyReal, p.loc));
          for (RsProd* q : r.prods) { if (q->k != RsProd::Name) { err(q->loc, "rand join takes production names only"); continue; } try { k->k.push_back(rsBind(*this, g, c, q, q->name, q->loc)); } catch (CompileError&) { if (quietBind || diag.errors >= diag.maxErrors) throw; } }
          { Instr& i = emit(g, Op::InitSlot, p.loc); i.t = (i32)k->slot; i.p = new Value; } Instr& i = emit(g, Op::RandSeq, p.loc); i.fl = RS_JOIN; i.p = k;
        } else {
          std::function<Stmt*(RsProd*)> conv1 = [&](RsProd* q) -> Stmt* {
            if (q->k == RsProd::Code) return q->code; if (q->k == RsProd::Name) { Stmt* s = item(SK::RsItem, q->loc); s->aux = q; return s; }
            Stmt* s = item(q->k == RsProd::If ? SK::If : q->k == RsProd::Repeat ? SK::Repeat : SK::Case, q->loc); s->e = q->e;
            if (q->k == RsProd::Case) { s->op = T::kw_case; for (size_t k = 0; k < q->sub.size(); k++) { CaseItem x; x.labels = q->labels[k]; x.isDefault = x.labels.empty(); x.body = conv1(q->sub[k]); s->cases.push_back(x); } } else { s->s1 = conv1(q->sub[0]); if (q->sub.size() > 1) s->s2 = conv1(q->sub[1]); } return s; };
          int left = 0; for (RsProd* q : r.prods) left += q->k != RsProd::Code; next(std::max(left, 1)); for (RsProd* q : r.prods) { stmt(g, conv1(q)); if (q->k != RsProd::Code && --left > 0) next(left); } }
        if (r.code) stmt(g, r.code); jmpEnd(); }
      if (ci) ci->dflt = here(g); for (int j : c.rets) g.c->i[(size_t)j].t = here(g); emit(g, Op::RandSeq, p.loc).fl = RS_RET; } }
  g.c->i[(size_t)out].t = here(g); for (int j : c.brk) g.c->i[(size_t)j].t = here(g);
  if (g.log) { std::function<void(BX*)> out1 = [&](BX* b) { if (!b) return; if (!usesFrame(b)) g.log->push_back(b); else for (BX* k : b->k) out1(k); }; for (BX* b : log) out1(b); }   // 규칙의 지역 변수는 감시 대상이 아니다
}
