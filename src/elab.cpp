// 설계 계층 생성: 모듈/인터페이스/패키지, generate, 포트 연결
#include "elab.h"
#include "net.h"
#include <fstream>
using namespace ast;

Elab* gElab = nullptr;

Scope* Elab::mkScope(Scope::K k, Atom name, Scope* parent, Scope* lex, SrcLoc l) {
  Scope* s = new Scope; s->ref = 1; s->otype = OT_SCOPE; s->k = k; s->name = name; s->parent = parent; s->lex = lex; s->loc = l;
  Scope* t = parent ? parent : lex; if (t) { s->unitExp = t->unitExp; s->precExp = t->precExp; s->automatic_ = t->automatic_; s->isProgram = t->isProgram; }
  if (parent) parent->kids.push_back(s); return s;
}
string hierName(const Scope* s) {
  if (!s) return "";
  if (s->k == Scope::Unit) return "$unit::"; if (s->k == Scope::Package) return *s->name; if (s->k == Scope::Class) return (s->lex && s->lex->k != Scope::Unit ? hierName(s->lex) + (s->lex->k == Scope::Package ? "::" : ".") : "") + s->cls->specName;
  string p = s->parent ? hierName(s->parent) : ""; string n = s->name ? *s->name : ""; bool bad = n.empty() || !(isalpha((u8)n[0]) || n[0] == '_'); for (char c : n) if (!isalnum((u8)c) && c != '_' && c != '$' && c != '[' && c != ']') bad = true;
  if (bad && !n.empty() && n[0] != '$') n = "\\" + n + " ";
  if (p.empty() || p == "$unit::") return n; return p + (s->parent->k == Scope::Class || s->parent->k == Scope::Package ? "::" : ".") + n;
}
Symbol* Elab::declare(Scope* s, Symbol::K k, Atom name, SrcLoc l) {
  auto it = s->syms.find(name);
  if (it != s->syms.end()) {
    Symbol* o = it->second;
    if (o->k == Symbol::FwdType || (o->implicitNet && k != Symbol::Net)) { u32 q = o->loc.seq; bool fwd = o->k == Symbol::FwdType; o->k = k; o->loc = l; if (fwd) o->loc.seq = q; return o; }
    if (k == Symbol::FwdType) return o;
    err(l, "'%s' is already declared in this scope (%s)", name->c_str(), locStr(o->loc).c_str()); Symbol* d = new Symbol; d->k = k; d->name = name; d->loc = l; d->sc = s; return d; }
  Symbol* y = new Symbol; y->k = k; y->name = name; y->loc = l; y->sc = s; s->syms[name] = y; s->order.push_back(y); return y;
}
void Elab::addEnum(Scope* s, TypeSpec* ts) {
  for (EnumItem& e : ts->items) {
    vector<Atom> ns; if (!e.lo) ns = {e.name}; else { i64 lo = constInt(e.lo, s), hi; if (e.hi) hi = constInt(e.hi, s); else { hi = lo - 1; lo = 0; } for (i64 i = lo; hi >= lo ? i <= hi : i >= hi; i += hi >= lo ? 1 : -1) ns.push_back(intern(*e.name + std::to_string(i))); }
    for (Atom n : ns) { auto it = s->syms.find(n); if (it != s->syms.end() && it->second->k == Symbol::EnumC && it->second->ts == ts) return; Symbol* y = declare(s, Symbol::EnumC, n, e.loc); y->ts = ts; y->ei = &e; }
  }
}
void Elab::enumsIn(Scope* s, TypeSpec* t) {
  if (!t) return; if (t->k == TypeSpec::Enum) addEnum(s, t);
  if (t->k == TypeSpec::Struct) for (VarDecl* m : t->members) enumsIn(s, m->type);
}
void Elab::declareVar(Scope* s, VarDecl* v, Item* it) {
  enumsIn(s, v->type);
  if (v->isParam) { Symbol* y = declare(s, Symbol::Param, v->name, v->loc); y->vd = v; y->isConst = false; (void)it; return; }
  if (v->isGenvar) { Symbol* y = declare(s, Symbol::Genvar, v->name, v->loc); y->state = 2; y->ty = tyInteger; return; }
  if (v->explicitVar && v->dir == Dir::InOut && s->k != Scope::Func) err(v->loc, "inout port '%s' cannot be a variable", v->name->c_str());
  auto f = s->syms.find(v->name); Symbol* y; bool net = v->net != T::Eof;
  if (f != s->syms.end() && (f->second->k == Symbol::Var || f->second->k == Symbol::Net) && f->second->vd && !f->second->ansi) {   // 비ANSI 포트와 본문 선언의 합치기
    y = f->second; bool oldPort = y->vd->dir != Dir::None, newPort = v->dir != Dir::None;
    if (oldPort != newPort && !y->vd2) {
      VarDecl* port = oldPort ? y->vd : v; VarDecl* body = oldPort ? v : y->vd; y->vd = port; y->vd2 = body; y->isPort = true; y->dir = port->dir;
      if (port->typeGiven) { err(v->loc, "port '%s' is already completely declared", v->name->c_str()); }
      if (body->net == T::Eof) { if (port->dir == Dir::In && opt.gen < 2009) err(body->loc, "input port '%s' cannot be declared as a variable", v->name->c_str()); if (port->dir == Dir::InOut) err(body->loc, "inout port '%s' cannot be a variable", v->name->c_str()); y->k = Symbol::Var; } else y->k = Symbol::Net;
      if (!oldPort) y->loc = v->loc; return; }
  }
  y = declare(s, net ? Symbol::Net : Symbol::Var, v->name, v->loc); y->vd = v; y->isConst = v->isConst; y->dir = v->dir; y->isPort = v->dir != Dir::None; y->ansi = v->ansiPort;
  if (v->life == 2 && !v->ansiPort) err(v->loc, "'%s': automatic lifetime is only allowed in procedural code", v->name->c_str());
}
void Elab::declareFunc(Scope* s, Item* it) {
  FuncDecl* f = it->fn;
  if (f->scope) return;   // 클래스 밖 정의: 나중에 처리
  Symbol* y = declare(s, Symbol::Func, f->name, f->loc); y->item = it; FuncInfo* fi = new FuncInfo; fi->name = f->name; fi->decl = f; fi->isTask = f->isTask; y->fn = fi;
  fi->automatic_ = f->life == 2 || (f->life == 0 && (s->automatic_ || s->k == Scope::Class)); fi->isStatic = f->isStatic; fi->isVirtual = f->isVirtual; fi->scope = s; y->isStatic = f->isStatic; y->isLocalAcc = f->isLocal; y->isProt = f->isProt;
}
void Elab::declareItem(Scope* s, Item* it) {
  switch (it->k) {
    case IK::Var: declareVar(s, it->var, it); break;
    case IK::Typedef: { enumsIn(s, it->type); Symbol* y = declare(s, Symbol::TypeS, it->name, it->loc); y->ts = it->type; y->dims = &it->dims; y->state = 0; break; }
    case IK::FwdTypedef: if (!s->syms.count(it->name)) fwdTypes.push_back(declare(s, Symbol::FwdType, it->name, it->loc)); break;
    case IK::NetType: { Symbol* y = declare(s, Symbol::NetType, it->name, it->loc); y->ts = it->type; y->item = it; break; }
    case IK::Func: declareFunc(s, it); break;
    case IK::Class: { Symbol* y = declare(s, Symbol::ClassS, it->name, it->loc); y->cdecl = it->cls; y->item = it; y->specs = new std::unordered_map<string, ClassType*>; if (it->cls->isInterface && it->cls->params.size() && it->cls->implements.size() + (it->cls->base != nullptr) > 1) ifaceGen.push_back(y); break; }
    case IK::Covergroup: { Symbol* y = declare(s, Symbol::CoverG, it->name, it->loc); y->item = it; break; }
    case IK::Property: case IK::Sequence: { Symbol* y = declare(s, it->k == IK::Property ? Symbol::Property : Symbol::Sequence, it->name, it->loc); y->item = it; break; }
    case IK::Let: { Symbol* y = declare(s, Symbol::Let, it->name, it->loc); y->item = it; break; }
    case IK::Modport: { Symbol* y = declare(s, Symbol::Modport, it->name, it->loc); y->item = it; break; }
    case IK::GenRegion: declareItems(s, it->items); break;
    case IK::Clocking: {
      Atom n = it->name ? it->name : intern("$default_clocking"); Symbol* y = declare(s, Symbol::Clocking, n, it->loc); y->item = it; if (it->clk->isDefault) s->defClocking = y; s->work.push_back(it);
      Scope* c = mkScope(Scope::ClockingB, n, s, s, it->loc); y->scope = c; for (ClockVar& v : it->clk->vars) { Symbol* cv = declare(c, Symbol::ClockVar, v.name, v.loc); cv->aux = &v; cv->item = it; cv->dir = v.dir; cv->scope = s; } declareItems(c, it->clk->items); break; }
    case IK::DefaultClocking: { Symbol* y = find(s, it->name); if (!y || y->k != Symbol::Clocking) err(it->loc, "'%s' is not a clocking block", it->name->c_str()); else s->defClocking = y; break; }
    case IK::DisableIff: s->defDisable = it->cond; break;
    case IK::Import: {
      Scope* p = package(it->pkg, it->loc); if (!p) { err(it->loc, "package '%s' not found", it->pkg->c_str()); break; }
      if (it->name) s->imported.insert({p, it->name}); if (!it->name) { bool dup = false; for (auto& x : s->stars) if (x.pkg == p) dup = true; if (!dup) s->stars.push_back({p, it->loc}); break; }
      Symbol* y = findIn(p, it->name); if (!y) { auto x = p->exported.find(it->name); if (x != p->exported.end()) y = x->second; }
      if (!y) { err(it->loc, "'%s' not found in package '%s'", it->name->c_str(), it->pkg->c_str()); break; }
      auto f = s->syms.find(it->name); if (f != s->syms.end() && f->second != y) err(it->loc, "import of '%s' conflicts with an existing declaration", it->name->c_str()); if (!s->syms.count(it->name)) s->impSeq[it->name] = it->loc.seq; s->syms[it->name] = y;
      if (y->k == Symbol::TypeS && y->ts && y->ts->k == TypeSpec::Enum && false) {} break; }
    case IK::Export: {
      if (!it->pkg) { for (auto& i : s->stars) for (auto* m : {&i.pkg->syms, &i.pkg->exported}) for (auto& kv : *m) if (s->mod->refs.count(kv.first) && !s->syms.count(kv.first)) s->exported.insert(kv); for (auto& kv : s->syms) s->exported.insert(kv); break; }
      Scope* p = package(it->pkg, it->loc); if (!p) { err(it->loc, "package '%s' not found", it->pkg->c_str()); break; }
      bool star = false; for (auto& i : s->stars) star |= i.pkg == p; auto got = [&](Atom n) { return star || s->imported.count({p, n}); };
      if (it->name) { Symbol* y = nullptr; auto a = p->syms.find(it->name); if (a != p->syms.end() && a->second->sc == p) y = a->second; else if (auto x = p->exported.find(it->name); x != p->exported.end()) y = x->second; if (!y) { err(it->loc, "'%s' not found in package '%s'", it->name->c_str(), it->pkg->c_str()); break; } if (!got(it->name)) { err(it->loc, "'%s' is exported but was not imported from package '%s'", it->name->c_str(), it->pkg->c_str()); break; }
        for (Item* q : s->mod->items) if (q->k == IK::Var && q->var->name == it->name) { err(it->loc, "'%s' cannot be exported: the package declares the same name (%s)", it->name->c_str(), locStr(q->loc).c_str()); break; } s->exported[it->name] = y; }
      else for (auto& kv : p->syms) if (kv.second->sc == p && (s->imported.count({p, kv.first}) || (star && s->mod->refs.count(kv.first) && !s->syms.count(kv.first)))) s->exported.insert(kv); break; }
    case IK::Defparam: for (auto& [l, r] : it->assigns) {
      PendDefparam d; d.val = r; d.sc = s; d.loc = it->loc; d.used = new bool(false); d.found = new bool(false); Expr* e = l; bool ok = true; vector<i64> ix;
      if (l->k == EK::Index || l->k == EK::PartSel) { err(l->loc, "defparam must override a whole parameter"); break; } while (ok) { if (e->k == EK::Index) { ix.insert(ix.begin(), constInt(e->a[1], s)); e = e->a[0]; } else if (e->k == EK::Member) { d.path.insert(d.path.begin(), {e->name, ix}); ix.clear(); e = e->a[0]; } else if (e->k == EK::Ident) { d.path.insert(d.path.begin(), {e->name, ix}); break; } else ok = false; }
      if (!ok || d.path.empty()) { err(it->loc, "invalid defparam target"); break; }
      if (d.path.size() == 1) { auto f = s->syms.find(d.path[0].first); if (f != s->syms.end() && f->second->k == Symbol::Param) { f->second->hasOvr = true; f->second->ovrE = r; f->second->ovrSc = s; *d.used = true; } }
      s->defparams.push_back(d); } break;
    case IK::Module: { ModuleDecl*& m = nestMods[{s->mod, it->mod->name}]; if (m && m != it->mod) err(it->loc, "'%s' is already defined (%s)", it->mod->name->c_str(), locStr(m->loc).c_str()); m = it->mod; it->mod->outer = s->mod; nested[it->mod] = s; break; }
    case IK::ElabTask: {
      const string& n = *it->target->name; string msg; size_t i0 = 0; if (n == "$fatal" && !it->target->a.empty()) i0 = 1; for (size_t i = i0; i < it->target->a.size(); i++) if (it->target->a[i] && it->target->a[i]->k == EK::String) msg += *it->target->a[i]->name;
      elabTasks.push_back({s, it}); (void)msg; break; }
    case IK::Constraint: if (s->k == Scope::Class && !it->cons->scope) { Symbol* y = declare(s, Symbol::Var, it->name, it->loc); y->k = Symbol::Specparam; y->state = 2; y->item = it; y->ty = tyVoid; } s->work.push_back(it); break;
    case IK::Attr: s->work.push_back(it); break;
    case IK::Specify: for (Item* x : it->items) if (x->k == IK::Var) declareItem(s, x); s->work.push_back(it); break;
    case IK::Gate: for (auto& d : it->insts) if (d.name) declare(s, Symbol::GateS, d.name, d.loc)->state = 2; s->work.push_back(it); break;
    case IK::Inst: { auto m = mods.find(it->name); if (m != mods.end() && m->second->kind == ModuleDecl::Primitive) for (auto& d : it->insts) if (d.name) declare(s, Symbol::GateS, d.name, d.loc)->state = 2; s->work.push_back(it); break; }
    case IK::GenIf: case IK::GenFor: case IK::GenCase: case IK::GenBlock: s->work.push_back(it); break;
    default: s->work.push_back(it);
  }
}
void Elab::declareItems(Scope* s, const vector<Item*>& items) { for (Item* it : items) if (it->k == IK::Import) declareItem(s, it); for (Item* it : items) if (it->k != IK::Import && it->k != IK::Export) declareItem(s, it); for (Item* it : items) if (it->k == IK::Export) declareItem(s, it); }

Scope* Elab::package(Atom n, SrcLoc l) {
  auto it = pkgs.find(n); if (it != pkgs.end()) return it->second;
  auto d = pkgDecls.find(n); if (d == pkgDecls.end()) return nullptr;
  ModuleDecl* m = d->second; auto cu = units.find(m->cu); Scope* s = mkScope(Scope::Package, n, nullptr, cu == units.end() ? unit : cu->second, m->loc); s->mod = m; s->unitExp = m->unitExp; s->precExp = m->precExp; s->automatic_ = m->life == 2; pkgs[n] = s; pkgOrder.push_back(s);
  declareItems(s, m->items); outOfBody(s, m->items); (void)l; return s;
}
void Elab::outOfBody(Scope* s, const vector<Item*>& items) {   // function C::f ... , constraint C::c
  for (Item* it : items) {
    Expr* sc = it->k == IK::Func ? it->fn->scope : it->k == IK::Constraint ? it->cons->scope : nullptr; if (!sc) continue;
    if (sc->k != EK::Ident) { err(it->loc, "invalid scope for an out-of-body definition"); continue; }
    Symbol* y = find(s, sc->name);
    if (!y) { err(it->loc, "'%s' is not declared", sc->name->c_str()); continue; }
    if (y->k == Symbol::ScopeS || y->k == Symbol::ScopeArr) continue;
    if (y->k != Symbol::ClassS) { err(it->loc, "'%s' is not a class", sc->name->c_str()); continue; }
    bool ok = false; for (Item* c : y->cdecl->items) {
      if (it->k == IK::Func && c->k == IK::Func && c->fn->name == it->fn->name && c->fn->isExtern) {
        if (c->fn->isTask != it->fn->isTask || c->fn->ports.size() != it->fn->ports.size()) err(it->loc, "definition of '%s' does not match its extern prototype", it->fn->name->c_str());
        if (c->fn->extDef) err(it->loc, "method '%s' is already defined (%s)", it->fn->name->c_str(), locStr(c->fn->extDef->loc).c_str()); else if (y->sc != s) err(it->loc, "method '%s' must be defined in the scope that declares class '%s'", it->fn->name->c_str(), sc->name->c_str()); else c->fn->extDef = it->fn;
        for (size_t i = 0; i < c->fn->ports.size() && i < it->fn->ports.size(); i++) { VarDecl *a = c->fn->ports[i], *b = it->fn->ports[i]; if (a->name != b->name) err(b->loc, "argument '%s' is named '%s' in the extern prototype (%s)", b->name->c_str(), a->name->c_str(), locStr(a->loc).c_str()); else if (a->dir != b->dir) err(b->loc, "the direction of argument '%s' differs from the extern prototype (%s)", b->name->c_str(), locStr(a->loc).c_str()); }
        if (!c->fn->dpiExport) { c->fn->body = it->fn->body; c->fn->decls = it->fn->decls; c->fn->items = it->fn->items; for (size_t i = 0; i < c->fn->ports.size() && i < it->fn->ports.size(); i++) { if (c->fn->ports[i]->name != it->fn->ports[i]->name) c->fn->ports[i]->name = it->fn->ports[i]->name; } c->fn->dpiExport = true; } ok = true; }
      if (it->k == IK::Constraint && c->k == IK::Constraint && c->cons->name == it->cons->name) { c->cons->items = it->cons->items; c->cons->hasBody = true; ok = true; } }
    if (!ok) err(it->loc, "'%s' has no matching prototype in class '%s'", it->k == IK::Func ? it->fn->name->c_str() : it->cons->name->c_str(), sc->name->c_str());
  }
}

// ---------------------------------------------------------------- 블록 스코프와 프레임
static bool hasFork(const Stmt* s) {
  if (!s) return false; if (s->k == SK::Fork) return true; if (s->k == SK::RandSequence) { bool h = false; rsCodes(s, [&](Stmt* b) { h |= hasFork(b); }); return h; }
  if (hasFork(s->s1) || hasFork(s->s2)) return true; for (Stmt* b : s->body) if (hasFork(b)) return true; for (auto& c : s->cases) if (hasFork(c.body)) return true; return false;
}
void Elab::declLocal(Scope* s, VarDecl* v, bool aut, FrameInfo* fi) {
  enumsIn(s, v->type); bool a = v->life == 2 || (v->life == 0 && aut);
  Symbol* y = declare(s, a ? Symbol::Local : Symbol::Var, v->name, v->loc); y->vd = v; y->isConst = v->isConst;
  if (a) { y->fi = fi; y->slot = fi->n++; } else y->usedProc = true;
}
void Elab::blockScopes(Scope* s, Stmt* st, bool aut, FrameInfo* fi) {
  if (!st) return;
  Scope* in = s;
  auto mk = [&](Atom n) { static Atom un = intern("unnamed$$"); string nm = n ? *n : *un + std::to_string(s->genCount++); in = mkScope(Scope::Block, intern(nm), s, s, st->loc); in->automatic_ = aut; in->fi = fi; in->fn = s->fn; in->cls = nullptr; s->blocks[st] = in; if (n) { Symbol* y = declare(s, Symbol::ScopeS, n, st->loc); y->scope = in; y->state = 2; } };
  switch (st->k) {
    case SK::Block: case SK::Fork: {
      if (st->label || !st->items.empty() || !st->decls.empty()) {
        mk(st->label); bool autoDecl = false; for (VarDecl* v : st->decls) if (v->life == 2 || (v->life == 0 && aut)) autoDecl = true;
        if (autoDecl && hasFork(st)) { FrameInfo* nf = new FrameInfo; nf->up = fi; fi = nf; in->fi = nf; s->fis[st] = nf; }
        for (Item* it : st->items) if (it->k == IK::Import) declareItem(in, it);
        for (Item* it : st->items) { if (it->k == IK::Var && !it->var->isParam) declLocal(in, it->var, aut, fi); else if (it->k != IK::Import) declareItem(in, it); } }
      if (st->k == SK::Fork) { for (Stmt* b : st->body) { FrameInfo* nf = new FrameInfo; nf->up = fi; in->fis[b] = nf; blockScopes(in, b, aut, nf); } return; }
      for (Stmt* b : st->body) blockScopes(in, b, aut, fi); return; }
    case SK::For: if (!st->decls.empty()) { if (st->inLabel && !hasFork(st)) { in = s; s->blocks[st] = s; } else mk(nullptr); if (hasFork(st)) { FrameInfo* nf = new FrameInfo; nf->up = fi; fi = nf; in->fi = nf; s->fis[st] = nf; } for (VarDecl* v : st->decls) declLocal(in, v, true, fi); } blockScopes(in, st->s1, aut, fi); return;
    case SK::Foreach: { if (st->inLabel && !hasFork(st)) { in = s; s->blocks[st] = s; } else mk(nullptr); if (hasFork(st)) { FrameInfo* nf = new FrameInfo; nf->up = fi; fi = nf; in->fi = nf; s->fis[st] = nf; } for (Expr* e : st->list) if (e) { Symbol* y = declare(in, Symbol::Local, e->name, e->loc); y->fi = fi; y->slot = fi->n++; y->isConst = false; } blockScopes(in, st->s1, aut, fi); return; }
    case SK::If: case SK::Case: if (hasMatch(st->e) || st->matches) {   // 패턴 변수의 범위는 패턴 식을 열쇠로 찾는다
      auto pat = [&](Expr* e, Stmt* b) { Scope* c = mkScope(Scope::Block, intern("unnamed$$" + std::to_string(s->genCount++)), s, s, e->loc); c->automatic_ = aut; c->fi = fi; c->fn = s->fn; c->cls = nullptr; s->blocks[(const Stmt*)e] = c; blockScopes(c, b, aut, fi); };
      if (st->k == SK::If) { pat(st->e, st->s1); blockScopes(s, st->s2, aut, fi); } else for (auto& c : st->cases) if (c.isDefault || c.labels.empty()) blockScopes(s, c.body, aut, fi); else pat(c.labels[0], c.body); return; }
      blockScopes(s, st->s1, aut, fi); blockScopes(s, st->s2, aut, fi); for (auto& c : st->cases) blockScopes(s, c.body, aut, fi); return;
    case SK::RandSequence: mk(nullptr); rsScopes(in, st, fi); return;
    case SK::ConcurrentAssert: case SK::Expect: if (st->item) { blockScopes(s, st->item->pass, aut, fi); blockScopes(s, st->item->fail, aut, fi); } return;
    default: blockScopes(s, st->s1, aut, fi); blockScopes(s, st->s2, aut, fi); for (Stmt* b : st->body) blockScopes(s, b, aut, fi); for (auto& c : st->cases) blockScopes(s, c.body, aut, fi);
  }
}
void Elab::procScopes(Scope* s, const vector<Item*>& items) {
  for (Item* it : items) if (it->k == IK::Always || it->k == IK::Initial || it->k == IK::Final) { FrameInfo* fi = new FrameInfo; s->fis[it->body] = fi; blockScopes(s, it->body, s->automatic_, fi); }
    else if (it->k == IK::Assert) { FrameInfo* fi = new FrameInfo; s->fis[it] = fi; blockScopes(s, it->pass, s->automatic_, fi); blockScopes(s, it->fail, s->automatic_, fi); }
}

// ---------------------------------------------------------------- 인스턴스
bool Elab::loadLib(Atom n) {
  for (auto& d : opt.libdirs) for (auto& x : opt.libexts) {
    string fn = d + "/" + *n + x; std::ifstream f(fn); if (!f) continue; if (!libSeen.insert(fn).second) continue;
    ParseResult r{}; r.unit = pr.unit; parseTokens(lex(preprocess({fn})), r, true); for (ModuleDecl* m : r.modules) { if (m->kind == ModuleDecl::Package) pkgDecls.emplace(m->name, m); else mods.emplace(m->name, m); } if (mods.count(n)) return true; }
  return false;
}
ModuleDecl* Elab::findModule(Atom n, SrcLoc, Scope* s) { for (ModuleDecl* o = s ? s->mod : nullptr; o; o = o->outer) { auto k = nestMods.find({o, n}); if (k != nestMods.end()) return k->second; } auto it = mods.find(n); if (it != mods.end()) return it->second; if (loadLib(n)) return mods[n]; return nullptr; }

Expr* Elab::actualFor(Scope* s, size_t i, bool& given) {   // 포트 i에 연결된 식
  given = false; if (!s->inst) return nullptr; const auto& cs = s->inst->conns; PortInfo& p = s->ports[i];
  if (cs.empty()) return nullptr;
  if (!cs[0].name && !cs[0].star) { if (i < cs.size()) { given = cs[i].e != nullptr; return cs[i].e; } return nullptr; }
  for (auto& c : cs) if (c.name && c.name == p.name) { given = true; if (c.implicit && !find(s->connScope, c.name, true, c.loc)) err(c.loc, "implicit connection .%s: no such name in the instantiating scope", c.name->c_str()); return c.e; }
  for (auto& c : cs) if (c.star && p.name) { if (quietFind(s->connScope, p.name, c.loc) && !lateHit) { given = true; return mkIdent(p.name, c.loc); } if (!p.vd || !p.vd->init) err(c.loc, "port '%s' of '%s' has no matching name for .*", p.name->c_str(), s->mod->name->c_str()); }
  return nullptr;
}
void Elab::ifacePort(Scope* s, PortInfo& p, VarDecl* d, size_t idx) {   // 인터페이스 포트를 실제 인스턴스에 연결
  p.isIf = true; Symbol* y = declare(s, Symbol::ScopeS, d->name, d->loc); y->state = 2; y->isPort = true; p.sym = y; y->viaModport = d->type->modport;
  bool given; Expr* e = actualFor(s, idx, given);
  if (!e) { if (s->inst || true) err(s->inst ? s->inst->loc : d->loc, "interface port '%s' is not connected", d->name->c_str()); throw CompileError{}; }
  Expr* x = e; Atom mp = nullptr; vector<i64> ix; Scope* cs = s->connScope;
  std::function<Symbol*(Expr*, vector<i64>&)> walk = [&](Expr* q, vector<i64>& idxs) -> Symbol* {
    if (q->k == EK::Ident) return find(cs, q->name, true);
    if (q->k == EK::Index) { Symbol* r = walk(q->a[0], idxs); idxs.push_back(constInt(q->a[1], cs)); return r; }
    if (q->k == EK::Member) { vector<i64> i2; Symbol* r = walk(q->a[0], i2); if (!r) return nullptr; Scope* t = r->k == Symbol::ScopeS ? r->scope : nullptr; if (r->k == Symbol::ScopeArr && !i2.empty()) { i64 k = r->al <= r->ar ? i2[0] - r->al : r->al - i2[0]; if (k >= 0 && k < (i64)r->arr.size()) t = r->arr[k]; } if (!t) return nullptr; Symbol* m = findIn(t, q->name); if (m && m->k == Symbol::Modport) { mp = q->name; idxs = i2; return r; } return m; }
    return nullptr; };
  Symbol* a = walk(x, ix); if (!a) { err(e->loc, "cannot find interface instance for port '%s'", d->name->c_str()); throw CompileError{}; }
  if (a->viaModport && !y->viaModport) y->viaModport = a->viaModport; if (mp) y->viaModport = mp;
  if (a->k == Symbol::ScopeS && ix.empty()) y->scope = a->scope;
  else if (a->k == Symbol::ScopeArr) {
    if (!ix.empty()) { i64 k = a->al <= a->ar ? ix[0] - a->al : a->al - ix[0]; if (k < 0 || k >= (i64)a->arr.size()) { err(e->loc, "interface array index out of range"); throw CompileError{}; } y->scope = a->arr[k]; }
    else if (!d->dims.empty()) { y->k = Symbol::ScopeArr; y->arr = a->arr; Type* dt = typeDims(tyLogic, d->dims, s, false); y->al = dt->l; y->ar = dt->r; if (dt->count() != a->arr.size()) err(e->loc, "interface array sizes differ for port '%s'", d->name->c_str()); }
    else if (s->connN == a->arr.size()) y->scope = a->arr[s->connIdx]; else { err(e->loc, "interface port '%s' needs a single instance", d->name->c_str()); throw CompileError{}; }
  } else { err(e->loc, "port '%s' must be connected to an interface instance", d->name->c_str()); throw CompileError{}; }
  if (y->scope && d->type->name && y->scope->mod->name != d->type->name->name) err(e->loc, "port '%s' expects interface '%s' but got '%s'", d->name->c_str(), d->type->name->name->c_str(), y->scope->mod->name->c_str());
  if (y->viaModport && y->scope && !y->scope->syms.count(y->viaModport)) err(e->loc, "interface '%s' has no modport '%s'", y->scope->mod->name->c_str(), y->viaModport->c_str());
}
void Elab::declPorts(Scope* s, ModuleDecl* m) {
  if (!m->ansi) return;
  size_t i = 0;
  for (Port& p : m->ports) {
    PortInfo pi{p.name, nullptr, p.e, Dir::In, p.loc, p.d}; s->ports.push_back(pi); PortInfo& q = s->ports.back();
    if (p.explicitName) { i++; continue; }
    VarDecl* d = p.d; q.dir = d->dir; bool isIf = false;
    if (d->type->k == TypeSpec::Named) { if (!d->type->name) isIf = true; else if (d->type->name->k == EK::Ident && !d->type->name->params) { if (!find(s, d->type->name->name)) { auto mi = mods.find(d->type->name->name); if (mi != mods.end() && mi->second->kind == ModuleDecl::Interface) isIf = true; } } }
    if (isIf) ifacePort(s, q, d, i); else { declareVar(s, d, nullptr); q.sym = s->syms[d->name]; q.sym->isPort = true; }
    i++;
  }
}
void Elab::portNonAnsi(Scope* s, ModuleDecl* m) {
  if (m->ansi) return;
  for (Port& p : m->ports) {
    PortInfo pi{p.name, nullptr, p.e, Dir::In, p.loc, nullptr};
    if (p.e && p.e->k == EK::Ident) { auto it = s->syms.find(p.e->name); if (it == s->syms.end() || !it->second->isPort) { if (it != s->syms.end() && it->second->k == Symbol::ScopeS) {} else err(p.loc, "port '%s' has no direction declaration", p.e->name->c_str()); } else { pi.sym = it->second; pi.dir = it->second->dir; it->second->idx = 1; } }
    else if (p.e) { std::function<void(Expr*)> w = [&](Expr* e) { if (e->k == EK::Ident) { auto it = s->syms.find(e->name); if (it != s->syms.end() && it->second->isPort) { pi.dir = it->second->dir; it->second->idx = 1; } else err(p.loc, "port '%s' has no direction declaration", e->name->c_str()); } else if (e->k == EK::Concat) for (Expr* x : e->a) w(x); else w(e->a[0]); }; w(p.e); }
    s->ports.push_back(pi); }
  for (Symbol* y : s->order) if (y->isPort && !y->idx && (y->k == Symbol::Var || y->k == Symbol::Net) && !m->portStar) { if (m->ports.empty()) warnAt(y->loc, "'%s' is declared as a port but the module has no port list", y->name->c_str()); else err(y->loc, "'%s' is declared as a port but is not in the port list", y->name->c_str()); }
}
static void scanItems(const vector<Item*>& v, std::unordered_set<Atom>& used, bool& force);
static string noDefault(ModuleDecl* m) { for (VarDecl* v : m->params) if (!v->isLocalParam && !v->init && !v->typeInit) return *v->name; return ""; }   // 기본값 없는 파라미터
Scope* Elab::makeInst(ModuleDecl* m, Atom name, Scope* parent, const vector<ParamArg>* params, SrcLoc l, bool top) {
  int depth = 0; for (Scope* p = parent; p; p = p->parent) if (p->mod == m && p->k != Scope::GenBlk) depth++;
  if (depth > 200) { err(l, "instantiation of '%s' is recursive without end", m->name->c_str()); throw CompileError{}; }
  auto cu = units.find(m->cu); Scope* lex = cu == units.end() ? unit : cu->second; auto ns = nested.find(m); if (ns != nested.end()) { lex = ns->second; for (Scope* p = parent; p; p = p->lex) if (p->mod == m->outer && p->k != Scope::GenBlk) { lex = p; break; } }
  Scope* s = mkScope(m->kind == ModuleDecl::Interface ? Scope::Interface : m->kind == ModuleDecl::Program ? Scope::Program : Scope::Module, name, parent, lex, l);
  s->mod = m; s->unitExp = m->unitExp; s->precExp = m->precExp; s->automatic_ = m->life == 2; s->isProgram = m->kind == ModuleDecl::Program; insts.push_back(s); instantiated.insert(m);
  if (!m->hasTimescale && !opt.timescale.empty()) { s->unitExp = defUnit; s->precExp = defPrec; }
  return s; (void)params; (void)top;
}
void Elab::fillInst(Scope* s, const vector<ParamArg>* params, SrcLoc l) {
  ModuleDecl* m = s->mod;
  declareItems(s, m->headerImports);
  for (VarDecl* v : m->params) declareVar(s, v, nullptr);
  // 본문 파라미터도 재정의 대상이 될 수 있다
  vector<Atom> order; for (VarDecl* v : m->params) if (!v->isLocalParam) order.push_back(v->name);
  if (!m->hasParamPorts) for (Item* it : m->items) if (it->k == IK::Var && it->var->isParam && !it->var->isLocalParam) order.push_back(it->var->name);
  std::map<Atom, std::pair<Expr*, SrcLoc>> ovr;
  if (params) { size_t pos = 0; for (auto& a : *params) {
    if (a.name) { bool ok = false; for (Atom n : order) if (n == a.name) ok = true; if (!ok) { bool local = false; for (VarDecl* v : m->params) if (v->name == a.name) local = true; for (Item* it : m->items) if (it->k == IK::Var && it->var->isParam && it->name == a.name) local = true; err(a.loc, local ? "parameter '%s' of '%s' cannot be overridden" : "module '%s' has no parameter '%s'", local ? a.name->c_str() : m->name->c_str(), local ? m->name->c_str() : a.name->c_str()); continue; } if (a.e) { if (ovr.count(a.name)) err(a.loc, "parameter '%s' is overridden twice", a.name->c_str()); ovr[a.name] = {a.e, a.loc}; } }   // .P()는 값을 주지 않는다
    else { if (pos >= order.size()) { err(a.loc, "too many parameter values for '%s'", m->name->c_str()); break; } if (a.e) ovr[order[pos]] = {a.e, a.loc}; pos++; } } }
  auto apply = [&] { for (auto& [n, e] : ovr) { auto it = s->syms.find(n); if (it != s->syms.end() && it->second->k == Symbol::Param && !it->second->hasOvr && e.first) { it->second->hasOvr = true; it->second->ovrE = e.first; it->second->ovrSc = s->connScope ? s->connScope : unit; } } };
  apply();
  if (s->parent == nullptr) for (auto& [k, v] : opt.params) { size_t d = k.find('.'); string pn = d == string::npos ? k : k.substr(d + 1); if (d != string::npos && k.substr(0, d) != *s->name) continue; ovrTop[{s, intern(pn)}] = v; }
  auto topOvr = [&] { for (auto& [k, v] : ovrTop) if (k.first == s) { auto it = s->syms.find(k.second); if (it == s->syms.end() || it->second->k != Symbol::Param || it->second->hasOvr) continue; PreOut po; po.text = v; vector<Token> tk = lex(po); ParseResult r{}; Parser ps(tk, r); it->second->hasOvr = true; it->second->ovrE = ps.expr(); it->second->ovrSc = unit; it->second->state = 0; } };
  topOvr(); applyDefparams(s);
  declPorts(s, m); declareItems(s, m->items); apply(); topOvr(); applyDefparams(s);
  portNonAnsi(s, m); procScopes(s, m->items); outOfBody(s, m->items);
  doGenerate(s, s->work); (void)l;
  std::unordered_set<Atom> used; bool f = false; for (Item* it : m->items) if (it->k == IK::Module) { if (used.empty()) { used.insert(nullptr); scanItems(m->items, used, f); }   // 인스턴스로 만들지 않은, 포트 없는 안쪽 모듈은 스스로 하나 생긴다 (23.4)
    ModuleDecl* n = it->mod; if (used.count(n->name) || !n->ports.empty() || n->portStar || n->kind == ModuleDecl::Interface || n->kind == ModuleDecl::Checker || !noDefault(n).empty()) continue; Item* i = new Item(*it); i->k = IK::Inst; i->mod = nullptr; InstDecl d{}; d.name = n->name; d.loc = it->loc; i->insts = {d}; instantiate(s, i); }
}
void Elab::applyDefparams(Scope* s) {   // 부모들의 defparam 중 이 스코프를 가리키는 것 적용
  vector<std::pair<Atom, i64>> rel;
  for (Scope* c = s; c; c = c->parent) {
    for (auto& d : c->defparams) {
      if (d.path.size() != rel.size() + 1) { // 앞부분이 c 자신이나 위쪽 스코프의 이름인 경로
        if (d.path.size() < rel.size() + 2) continue; size_t k = d.path.size() - rel.size() - 1; Scope* q = c; bool hit = true;
        for (; k-- > 0 && hit; q = q->parent) { if (!q || !q->name) { hit = false; break; } auto& [n, ix] = d.path[k]; string bn = *q->name; if (q->isArr) bn = bn.substr(0, bn.rfind('[')); hit = *n == bn && (q->isArr ? !ix.empty() && ix[0] == q->arrIdx : ix.empty()); if (!hit && !k && ix.empty() && q->mod && q->k != Scope::GenBlk && q->mod->name == n) hit = true; if (!hit) break; }
        if (!hit) continue; }
      size_t off = d.path.size() - rel.size() - 1; bool ok = true;
      for (size_t i = 0; i < rel.size() && ok; i++) { auto& [n, ix] = d.path[off + i]; if (n != rel[rel.size() - 1 - i].first) ok = false; i64 want = rel[rel.size() - 1 - i].second; if (ok && (ix.empty() ? want != INT64_MIN : ix[0] != want)) ok = false; }
      if (!ok || rel.empty()) continue;
      auto it = s->syms.find(d.path.back().first); if (it == s->syms.end() || it->second->k != Symbol::Param) continue; Symbol* y = it->second;
      if (y->vd->isLocalParam || y->vd->isTypeParam) { err(d.loc, "defparam cannot change %s '%s'", y->vd->isTypeParam ? "type parameter" : "localparam", y->name->c_str()); *d.used = true; continue; }
      if (y->state == 2 && !*d.used) { err(d.loc, "defparam for '%s' comes too late", y->name->c_str()); }
      y->hasOvr = true; y->ovrE = d.val; y->ovrSc = d.sc; *d.used = true; }
    string bn = c->name ? *c->name : ""; i64 ix = INT64_MIN; if (c->isArr) { bn = bn.substr(0, bn.rfind('[')); ix = c->arrIdx; } rel.push_back({intern(bn), ix});
  }
}
void Elab::lateDefparam(PendDefparam& d) {   // 이름 있는 블록이나 task 안의 파라미터: 인스턴스를 모두 만든 뒤 경로를 따라 찾는다
  if (d.path.size() < 2) return; Symbol* y = nullptr; Scope* s = nullptr;
  for (size_t i = 0; i < d.path.size(); i++) {
    auto& [n, ix] = d.path[i]; y = i ? findIn(s, n) : findUp(d.sc, n); if (i && i + 1 == d.path.size()) *d.found = true; if (!y) return; if (i + 1 == d.path.size()) break; s = nullptr;
    if (y->k == Symbol::ScopeS && ix.empty()) s = y->scope; else if (y->k == Symbol::Func && ix.empty() && y->fn->decl) { fnDecls(y->fn); s = y->fn->body; }
    else if (y->k == Symbol::ScopeArr && ix.size() == 1) { if (y->isRef) { auto& v = *(vector<i64>*)y->aux; for (size_t k = 0; k < v.size(); k++) if (v[k] == ix[0]) s = y->arr[k]; } else if (!y->aux) { i64 k = y->al <= y->ar ? ix[0] - y->al : y->al - ix[0]; if (k >= 0 && k < (i64)y->arr.size()) s = y->arr[k]; } }
    if (!s) return; }
  if (y->k != Symbol::Param) return; *d.used = true;
  if (y->vd->isLocalParam) { err(d.loc, "defparam cannot change localparam '%s'", y->name->c_str()); return; }
  if (y->state == 2) { err(d.loc, "defparam for '%s' comes too late", y->name->c_str()); return; } y->hasOvr = true; y->ovrE = d.val; y->ovrSc = d.sc;
}
void Elab::instantiate(Scope* p, Item* it) {
  ModuleDecl* m = findModule(it->name, it->loc, p); if (m && p->isProgram && m->kind != ModuleDecl::Checker) { err(it->loc, "'%s' cannot be instantiated in a program", it->name->c_str()); return; }
  if (!m) { Symbol* y = find(p, it->name); if (y && y->k == Symbol::Property) return; err(it->loc, "unknown module type '%s'", it->name->c_str()); return; }
  if (m->kind == ModuleDecl::Primitive) return;   // bindBodies에서 처리
  if (m->kind == ModuleDecl::Package || m->kind == ModuleDecl::Checker) { err(it->loc, m->kind == ModuleDecl::Checker ? "checkers are not supported ('%s')" : "'%s' is not a module", it->name->c_str()); return; }
  for (InstDecl& d : it->insts) {
    if (!d.name) { err(d.loc, "module instance needs a name"); continue; }
    auto one = [&](Atom n, i64 ix, u32 cnt, i64 arr) -> Scope* {
      Scope* s = makeInst(m, n, p, &it->params, d.loc, false); s->inst = &d; s->connScope = p; s->connIdx = ix; s->connN = cnt; if (cnt > 1 || !d.dims.empty()) { s->isArr = true; s->arrIdx = arr; } return s; };
    if (d.dims.empty()) { Symbol* y = declare(p, Symbol::ScopeS, d.name, d.loc); y->state = 2; y->scope = one(d.name, -1, 1, 0); fillInst(y->scope, &it->params, d.loc); }
    else {
      Type* t = typeDims(tyLogic, d.dims, p, false); if (t->k != Type::Fixed) { err(d.loc, "instance array needs a constant range"); continue; }
      Symbol* y = declare(p, Symbol::ScopeArr, d.name, d.loc); y->state = 2; y->al = t->l; y->ar = t->r;
      if (d.dims.size() > 1) { u32 inner = t->el->count(); y->aux = t; u32 tot = t->count() * inner; for (u32 i = 0; i < tot; i++) { i64 a = t->l <= t->r ? t->l + i / inner : t->l - i / inner; i64 b = t->el->l <= t->el->r ? t->el->l + i % inner : t->el->l - i % inner; Scope* s = one(intern(*d.name + "[" + std::to_string(a) + "][" + std::to_string(b) + "]"), i, tot, a); y->arr.push_back(s); fillInst(s, &it->params, d.loc); } continue; }
      u32 n = t->count(); for (u32 i = 0; i < n; i++) { i64 a = t->l <= t->r ? t->l + i : t->l - i; Scope* s = one(intern(*d.name + "[" + std::to_string(a) + "]"), i, n, a); y->arr.push_back(s); fillInst(s, &it->params, d.loc); } }
  }
}
void Elab::doGenerate(Scope* s, const vector<Item*>& items) {
  vector<Item*> v = items;   // instantiate 중 work가 바뀔 수 있어 복사
  for (Item* it : v) if (it->k == IK::Inst) { ModuleDecl* m = findModule(it->name, it->loc, s); if (m && m->kind == ModuleDecl::Interface) instantiate(s, it); }
  int num = 0;
  for (Item* it : v) switch (it->k) {
    case IK::Inst: { ModuleDecl* m = findModule(it->name, it->loc, s); if (!m || m->kind != ModuleDecl::Interface) instantiate(s, it); break; }
    case IK::GenIf: case IK::GenFor: case IK::GenCase: case IK::GenBlock: genConstruct(s, it, ++num); break;
    default: break; }
}
void Elab::genConstruct(Scope* s, Item* it, int num) {
  struct Keep { bool &v, o; ~Keep() { v = o; } } keep{noSpec, noSpec};
  auto autoName = [&] { string n = "genblk" + std::to_string(num); while (s->syms.count(intern(n))) n = "genblk0" + n.substr(6); return intern(n); };
  auto fill = [&](Scope* g, Item* body) { g->mod = s->mod; declareItems(g, body->items); procScopes(g, body->items); outOfBody(g, body->items); doGenerate(g, g->work); };
  auto body = [&](Item* b) {
    if (!b) return;
    if (b->genIndex == -1 && b->items.size() == 1 && (b->items[0]->k == IK::GenIf || b->items[0]->k == IK::GenCase)) { genConstruct(s, b->items[0], num); return; }
    if (b->items.empty() && !b->named) { }
    Atom n = b->named ? b->name : autoName(); Scope* g = mkScope(Scope::GenBlk, n, s, s, b->loc); Symbol* y = declare(s, Symbol::ScopeS, n, b->loc); y->scope = g; y->state = 2; fill(g, b); };
  auto boolConst = [&](Expr* e) -> int { noSpec = true; BX* b = bindC(e, s); noSpec = keep.o; if (!b->isConst) { err(e->loc, "generate condition must be constant"); return 0; } return b->cv.isTrue(); };
  switch (it->k) {
    case IK::GenBlock: body(it); break;
    case IK::GenIf: body(boolConst(it->cond) ? it->then_ : it->else_); break;
    case IK::GenCase: {
      BX* c = bindC(it->cond, s); Item* def = nullptr; bool hasDef = false;
      for (auto& ci : it->cases) { if (ci.labels.empty()) { def = ci.body; hasDef = true; continue; } for (Expr* l : ci.labels) { BX* b = bindC(l, s); u32 w = std::max(c->ty->w, b->ty->w); bool sg = c->ty->sg && b->ty->sg; if (!b->isConst || !c->isConst) { err(l->loc, "generate case item must be constant"); return; }
        bool eq; if (c->ty->k == Type::Str || b->ty->k == Type::Str) eq = evalConst(conv(c, tyString, l->loc)).str() == evalConst(conv(b, tyString, l->loc)).str(); else { u64 *x = WTMP(w), *y = WTMP(w); wv::resize(x, w, c->cv.words(), c->cv.w, sg); wv::resize(y, w, b->cv.words(), b->cv.w, sg); eq = wv::same(x, y, w); }
        if (eq) { body(ci.body); return; } } }
      if (hasDef) body(def); break; }
    case IK::GenFor: {
      Symbol* gv = nullptr; if (!it->genvarDecl) { gv = find(s, it->name); if (!gv || gv->k != Symbol::Genvar) { err(it->loc, "'%s' is not a genvar", it->name->c_str()); return; } if (gv->hasOvr) { err(it->loc, "genvar '%s' is already used by an enclosing generate loop", it->name->c_str()); return; } }
      Scope* tmp = new Scope; tmp->k = Scope::GenBlk; tmp->lex = s; tmp->parent = s; tmp->mod = s->mod; Symbol* v = new Symbol; v->k = Symbol::Genvar; v->name = it->name; v->ty = tyInteger; v->state = 2; v->sc = tmp; v->loc = it->loc; tmp->syms[it->name] = v; v->val = Value::mkInt(32, 0); v->hasOvr = true;
      Value iv = constVal(it->init, s); if (iv.k != VK::Int || iv.hasX()) { err(it->loc, "genvar initial value must be a constant without x/z"); return; } v->val = Value::mkInt(32, iv.words()[0]);
      Item* b = it->then_; Atom n = b->named ? b->name : autoName(); Symbol* y = declare(s, Symbol::ScopeArr, n, b->loc); y->state = 2; y->al = 0; y->ar = -1; auto* idxs = new vector<i64>; y->aux = idxs; y->isRef = true; std::unordered_set<i64> seen; size_t cnt = 0;
      for (;;) {
        BX* c = bindC(it->cond, tmp); if (!c->isConst) { err(it->loc, "generate loop condition must be constant"); return; } if (!c->cv.isTrue()) break;
        i64 val = (i32)v->val.a; if (!seen.insert(val).second) { err(it->loc, "generate loop repeats genvar value %ld", (long)val); return; }
        if (++cnt > 1000000) { err(it->loc, "generate loop does not terminate"); return; }
        Scope* g = mkScope(Scope::GenBlk, intern(*n + "[" + std::to_string(val) + "]"), s, s, b->loc); g->isArr = true; g->arrIdx = val; Symbol* lv = new Symbol(*v); lv->sc = g; g->syms[it->name] = lv; g->order.push_back(lv); y->arr.push_back(g); idxs->push_back(val); fill(g, b);
        Expr* st = it->step; Value nv; if (st->k == EK::IncDec) { if (st->a[0]->k != EK::Ident || st->a[0]->name != it->name) { err(it->loc, "generate loop must update its genvar"); return; } nv = Value::mkInt(32, (u64)(val + (st->op == T::PlusPlus ? 1 : -1))); }
        else { if (st->a[0]->k != EK::Ident || st->a[0]->name != it->name) { err(it->loc, "generate loop must update its genvar"); return; } Expr* r = st->a[1]; if (st->op != T::Assign) { static const std::map<T, T> m = {{T::PlusEq, T::Plus}, {T::MinusEq, T::Minus}, {T::StarEq, T::Star}, {T::SlashEq, T::Slash}, {T::PercentEq, T::Percent}, {T::AndEq, T::And}, {T::OrEq, T::Or}, {T::XorEq, T::Xor}, {T::ShlEq, T::Shl}, {T::ShrEq, T::Shr}, {T::AShlEq, T::AShl}, {T::AShrEq, T::AShr}}; Expr* be = new Expr; be->k = EK::Binary; be->op = m.at(st->op); be->loc = st->loc; be->a = {st->a[0], r}; r = be; } nv = constVal(r, tmp); if (nv.k != VK::Int || nv.hasX()) { err(it->loc, "genvar value must be a known constant"); return; } nv = Value::mkInt(32, nv.words()[0]); }
        v->val = nv; }
      break; }
    default: break;
  }
}

// ---------------------------------------------------------------- 신호 연결
void Elab::resolveAll(Scope* s) {
  for (size_t i = 0; i < s->order.size(); i++) { Symbol* y = s->order[i]; if (y->k == Symbol::Var || y->k == Symbol::Net || y->k == Symbol::Param || y->k == Symbol::TypeS) { try { resolve(y); } catch (CompileError&) { if (diag.errors > diag.maxErrors) throw; y->state = 2; if (!y->ty) y->ty = tyLogic; if (!y->sig && (y->k == Symbol::Var || y->k == Symbol::Net)) { y->sig = new Signal; y->sig->ty = tyLogic; y->sig->sym = y; y->sig->v = Value::mkX(1); } } }
    if ((y->k == Symbol::Var) && y->vd && y->vd->init && !y->isPort) inits.push_back({y, s}); else if (y->k == Symbol::Var && y->isPort && y->dir == Dir::Out && y->vd->init) inits.push_back({y, s}); else if (y->k == Symbol::Var && y->vd2 && y->vd2->init) inits.push_back({y, s});
    if (y->k == Symbol::ClassS && y->cdecl->params.empty()) { ClassType* c = specialize(y, nullptr, s, y->loc); if (c) queueBodies(c); }
    if (y->k == Symbol::Func && y->fn->decl && !y->fn->decl->proto) need(y->fn); }
  for (size_t i = 0; i < s->kids.size(); i++) if (s->kids[i]->k != Scope::Func && s->kids[i]->k != Scope::Class) resolveAll(s->kids[i]);
}
void Elab::implicitNets(Expr* e, Scope* s) {   // 위쪽 인스턴스의 이름은 보지 않는다 (6.10)
  if (!e) return;
  if (e->k == EK::Ident && !e->params) { if (Symbol* o = quietFind(s, e->name, e->loc)) { if (lateHit && o->implicitNet) o->loc = e->loc; return; }   // 암시적 net은 가장 먼저 쓰인 자리에서 선언된다
    ModuleDecl* m = s->mod; if (!m || m->noDefaultNet) return; Symbol* y = declare(s, Symbol::Net, e->name, e->loc); y->implicitNet = true; y->state = 0; VarDecl* v = new VarDecl; v->name = e->name; v->loc = e->loc; v->type = new TypeSpec; v->type->loc = e->loc; v->net = m->defaultNet; y->vd = v; resolve(y); return; }
  if (e->k == EK::Call || e->k == EK::Member || e->k == EK::Scope || e->k == EK::Cast) { if (e->k == EK::Call) for (size_t i = 1; i < e->a.size(); i++) implicitNets(e->a[i], s); return; }
  if (e->k == EK::Pattern || e->k == EK::Number || e->k == EK::String) return;
  for (Expr* x : e->a) if (x) implicitNets(x, s);
}
bool Elab::sigRef(BX* b, Signal*& s, u32& leaf, i64& lsb, u32& w, bool& part) {   // 신호의 고정된 부분을 가리키는 식인지
  if (b->op == BO::Sig) { s = b->sig; leaf = (u32)b->n; lsb = 0; w = b->ty->w; part = false; return true; }
  if (b->op == BO::Sel && b->k.size() == 1) { i64 l0; u32 w0; bool p0; if (!sigRef(b->k[0], s, leaf, l0, w0, p0)) return false; if (b->n < 0 || b->n + b->sw > w0) return false; lsb = l0 + b->n; w = b->sw; part = true; return true; }
  if (b->op == BO::Elem && b->k[1]->isConst && b->k[0]->ty->k == Type::Fixed) { i64 l0; u32 w0; bool p0; if (!sigRef(b->k[0], s, leaf, l0, w0, p0)) return false; if (b->k[1]->cv.hasX()) return false; i64 i = b->k[0]->ty->pos(b->k[1]->cv.toI64(b->k[1]->ty->sg)); if (i < 0 || i >= (i64)b->k[0]->ty->count()) return false; leaf += (u32)i * b->k[0]->ty->el->leaves; lsb = 0; w = b->ty->w; part = false; return true; }
  if (b->op == BO::Field && !b->k[0]->ty->bits() && !b->k[0]->ty->isUnion) { i64 l0; u32 w0; bool p0; if (!sigRef(b->k[0], s, leaf, l0, w0, p0)) return false; leaf += b->k[0]->ty->f[b->n].off; lsb = 0; w = b->ty->w; part = false; return true; }
  return false;
}
void Elab::lvTargets(BX* l, vector<BX*>& out) { if (l->op == BO::Concat || l->op == BO::Agg) for (BX* k : l->k) lvTargets(k, out); else if (l->op == BO::Stream) for (BX* k : l->k) lvTargets(k, out); else if (l->op == BO::Conv) lvTargets(l->k[0], out); else out.push_back(l); }
void Elab::noteDrive(Scope* s, Expr* e) {
  if (!e) return; implicitNets(e, s); bool q = quietBind; quietBind = true;
  try { vector<BX*> t; lvTargets(bind(e, s), t); for (BX* b : t) { Signal* g; u32 lf, w; i64 ls; bool p; if (sigRef(b, g, lf, ls, w, p)) { u32 n = b->ty->leaves; for (u32 i = 0; i < n && n < 4096; i++) g->drives.push_back({lf + i, p ? ls : 0, p ? w : ~0u}); if (n >= 4096) g->drives.push_back({lf, 0, ~0u}); } else { BX* r = b; while (!r->k.empty() && (r->op == BO::Sel || r->op == BO::Elem || r->op == BO::Field)) r = r->k[0]; if (r->op == BO::Sig) for (u32 i = 0; i < std::min(4096u, r->ty->leaves); i++) r->sig->drives.push_back({(u32)r->n + i, 0, ~0u}); } } } catch (CompileError&) {}
  quietBind = q;
}
static int gateOutputs(T k, size_t n) { switch (k) { case T::kw_buf: case T::kw_not: return (int)n - 1; case T::kw_tran: case T::kw_rtran: case T::kw_tranif0: case T::kw_tranif1: case T::kw_rtranif0: case T::kw_rtranif1: return 2; default: return 1; } }
void Elab::scanDrives(Scope* s) {
  for (Item* it : s->work) {
    if (it->k == IK::Specify) noteDelayed(s, it);
    if (it->k == IK::ContAssign) for (auto& [l, r] : it->assigns) { if (opt.gen < 2001 && l->k == EK::Ident && !find(s, l->name, false)) { err(l->loc, "'%s' must be declared before it is assigned in Verilog-1995", l->name->c_str()); continue; } noteDrive(s, l); }
    else if (it->k == IK::Gate) for (auto& d : it->insts) { int n = gateOutputs(it->kw, d.conns.size()); for (size_t i = 0; i < d.conns.size(); i++) { if ((int)i < n) noteDrive(s, d.conns[i].e); else implicitNets(d.conns[i].e, s); } }
    else if (it->k == IK::Inst) { ModuleDecl* m = findModule(it->name, it->loc, s); if (m && m->kind == ModuleDecl::Primitive) for (auto& d : it->insts) for (size_t i = 0; i < d.conns.size(); i++) { if (!i) noteDrive(s, d.conns[i].e); else implicitNets(d.conns[i].e, s); } } }
  for (Symbol* y : s->order) if (y->k == Symbol::Net && y->sig) { VarDecl* v = y->vd2 ? y->vd2 : y->vd; if (v && v->init && !(y->isPort && y->dir == Dir::In)) for (u32 i = 0; i < y->ty->leaves; i++) y->sig->drives.push_back({i, 0, ~0u}); }
  for (Scope* c : s->kids) {
    if (c->inst) for (size_t i = 0; i < c->ports.size(); i++) { bool g; if (c->ports[i].isIf) continue; Expr* e = actualFor(c, i, g); if (!e) continue; Dir d = c->ports[i].dir; if (d == Dir::Out || d == Dir::InOut) noteDrive(s, e); else implicitNets(e, s); }
    if (c->k != Scope::Func && c->k != Scope::Class && c->k != Scope::Block && c->k != Scope::ClockingB) scanDrives(c); }
}
static bool rootOf(Signal*& s, u32& leaf, i64& lsb, bool& part) { int n = 0; while (s->alias) { leaf += s->aLeaf; if (s->aPart) { lsb += s->aLsb; part = true; } s = s->alias; if (++n > 10000) return false; } return true; }
void Elab::link(Signal* s, Signal* to, u32 leaf, i64 lsb, u32 w, bool part) {
  bool p2 = part; i64 l2 = lsb; u32 lf = leaf; Signal* r = to; rootOf(r, lf, l2, p2); if (r == s) return; s->alias = r; s->aLeaf = lf; s->aLsb = l2; s->aPart = p2; r->flags |= s->flags & SF_NET;
  if (s->netKind != T::Eof && r->netKind != T::Eof && s->netKind != T::kw_wire && s->netKind != T::kw_tri && !part && (r->netKind == T::kw_wire || r->netKind == T::kw_tri)) r->netKind = s->netKind;
  (void)w;
}
void Elab::connect(Scope* s) {
  for (Scope* c : s->kids) {
    if (c->k == Scope::Func || c->k == Scope::Class || c->k == Scope::Block || c->k == Scope::ClockingB) continue;
    if (c->inst) {
      const auto& cs = c->inst->conns; bool named = !cs.empty() && (cs[0].name || cs[0].star);
      if (!named) { size_t n = cs.size(); if (n == 1 && !cs[0].e) n = 0; if (n > c->ports.size()) err(c->inst->loc, "too many port connections for '%s' (%zu given, %zu expected)", c->mod->name->c_str(), n, c->ports.size()); }
      else { std::unordered_set<Atom> seen; for (auto& k : cs) if (k.name) { bool ok = false; for (auto& p : c->ports) if (p.name == k.name) ok = true; if (!ok) err(k.loc, "module '%s' has no port '%s'", c->mod->name->c_str(), k.name->c_str()); if (!seen.insert(k.name).second) err(k.loc, "port '%s' is connected twice", k.name->c_str()); } }
      for (size_t i = 0; i < c->ports.size(); i++) if (!c->ports[i].isIf) { bool g; Expr* e = actualFor(c, i, g); try { connectPort(c, c->ports[i], e, g); } catch (CompileError&) { if (diag.errors > diag.maxErrors) throw; } } }
    connect(c); }
}
static int nDrives(const Signal* s, u32 leaf, i64 lsb, u32 w, bool part) {   // 이 신호 구간에 겹치는 드라이버 수
  int n = 0; for (auto& d : s->drives) if (d.leaf == leaf && !(part && d.w != ~0u && (d.lsb + (i64)d.w <= lsb || lsb + (i64)w <= d.lsb))) n++; return n;
}
static bool overlaps(const Signal* s, u32 leaf, i64 lsb, u32 w, bool part) { return nDrives(s, leaf, lsb, w, part) > 1; }   // 다른 드라이버가 겹치는지(자기 연결 하나는 제외)
static bool plainConn(const BX* b) { if (b->op == BO::Concat) { for (BX* k : b->k) if (!plainConn(k)) return false; return true; } return b->op != BO::Stream && b->op != BO::Agg && b->op != BO::Conv; }   // 포트 버퍼가 비트를 차례대로 이을 수 있는 실제 인자: 신호 조각이나 그 연결. 스트리밍은 순서가 달라 버퍼를 두지 않는다
BX* Elab::lvPart(BX* b, u32 off, u32 w, SrcLoc l) {   // 연결식의 일부. 한 조각 안에 들지 않으면 null
  if (b->op != BO::Concat) return off == 0 && w == b->ty->w ? b : partSel(b, off, w, l);
  u32 p = b->ty->w; for (BX* k : b->k) { p -= k->ty->w; if (off >= p && off + w <= p + k->ty->w) return lvPart(k, off - p, w, l); } return nullptr;
}
void Elab::connectConcat(Scope* c, PortInfo& p, Expr* e, SrcLoc l) {   // .p({a, b}): 이어 붙인 포트는 구성원마다 방향에 맞게 연결한다 (23.2.2.1)
  Scope* ps = c->connScope; vector<BX*> m; std::function<void(Expr*)> add = [&](Expr* x) { if (x->k == EK::Concat) for (Expr* y : x->a) add(y); else m.push_back(bind(x, c)); }; add(p.e); u32 w = 0; for (BX* b : m) { if (!b->ty->bits()) { err(b->loc, "a member of a concatenated port must be a packed value"); return; } w += b->ty->w; }
  BX* out = e ? bind(e, ps, tyBits(w, false, true)) : nullptr; if (out && !out->ty->bits()) { err(l, "port '%s' cannot connect to %s", p.name ? p.name->c_str() : "?", tyName(out->ty).c_str()); return; }
  if (out && c->isArr && c->connN > 1 && out->ty->w == w * c->connN) out = lvPart(out, (c->connN - 1 - c->connIdx) * w, w, l); if (!out && e) { err(l, "connection of an instance array must split at whole parts"); return; }
  auto isNet = [&](BX* b) { Signal* s; u32 lf, n; i64 ls; bool part; return sigRef(b, s, lf, ls, n, part) && (s->flags & SF_NET); }; u32 off = w;
  for (BX* b : m) {
    off -= b->ty->w; BX* r = b; while (!r->k.empty()) r = r->k[0]; Symbol* y = r->sym; Dir dir = y ? y->dir : Dir::In;
    if (!out) { if (dir == Dir::In && c->mod->unconnDrive != T::Eof && y && y->sig) y->sig->netKind = c->mod->unconnDrive == T::kw_pull1 ? T::kw_tri1 : T::kw_tri0; continue; }
    vector<std::pair<u32, u32>> cut; { u32 q = out->ty->w; std::function<void(BX*)> go = [&](BX* x) { if (x->op == BO::Concat) { for (BX* k : x->k) go(k); return; } q -= x->ty->w; u32 lo = std::max(q, off), hi = std::min(q + x->ty->w, off + b->ty->w); if (lo < hi) cut.push_back({lo, hi - lo}); }; go(out); }   // 양쪽의 경계로 자른다
    for (auto& [lo, n] : cut) {
      BX *o = lvPart(out, lo, n, l), *i = lvPart(b, lo - off, n, l); if (isNet(o) && isNet(i)) { pendTran.push_back({c, i, o, l}); continue; }
      if (dir == Dir::In) pendCA.push_back({c, i, o, l}); else if (dir == Dir::Out) { if (!isLv(o)) { err(l, "output port must be connected to a net or variable"); return; } pendCA.push_back({ps, o, i, l}); } else { err(l, "inout port must be connected to a net"); return; } }
    if (dir == Dir::In && out->ty->w < off + b->ty->w && out->ty->w > off) pendCA.push_back({c, lvPart(b, out->ty->w - off, off + b->ty->w - out->ty->w, l), mkConst(Value::mkInt(off + b->ty->w - out->ty->w, 0), tyBits(off + b->ty->w - out->ty->w, false, true), l), l});
  }
}
void Elab::connectPort(Scope* c, PortInfo& p, Expr* e, bool given) {
  Scope* ps = c->connScope; Symbol* y = p.sym; bool isArr = c->isArr && c->connN > 1; SrcLoc l = e ? e->loc : c->inst->loc;
  if (!y) {   // 식으로 된 포트
    if (p.e && p.e->k == EK::Concat && (!opt.specify || !e)) { connectConcat(c, p, e, l); return; }
    if (!p.e || !e) return; BX* in = bind(p.e, c); BX* out = bind(e, ps, in->ty);
    if (p.dir == Dir::In) pendCA.push_back({c, in, out, l}); else { if (out->ty->bits() && !isLv(out)) { err(l, "output port must be connected to a net or variable"); return; } pendCA.push_back({ps, out, in, l}); } return; }
  resolve(y); Type* pt = y->ty; Signal* sg = y->sig; ModPath* mp = opt.specify && e && (p.dir == Dir::Out || p.dir == Dir::InOut) ? specPort(c, y) : nullptr;
  if (mp && y->k == Symbol::Var) {   // 변수 출력의 경로 지연: 변수는 그대로 두고 지연된 net을 하나 끼워 부모에 연결한다
    Symbol* d = new Symbol(*y); d->k = Symbol::Net; d->vd2 = nullptr; Signal* g = new Signal; g->ty = pt; g->sym = d; g->flags |= SF_NET; g->netKind = T::kw_wire; g->v = defValZ(pt); d->sig = g; netSigs.push_back(g); pendCA.push_back({c, symRef(d, l, c), symRef(y, l, c), l, mp}); y = d; sg = g; mp = nullptr; }
  if (!e) {
    if (p.dir == Dir::In) { VarDecl* v = y->vd; if (v && v->init && !given) {   // .p()로 비워 두면 기본값을 쓰지 않는다
 BX* dv = assignConv(bindC(v->init, c, pt), pt, l); if (!dv->isConst) { err(v->init->loc, "the default value of port '%s' must be constant", y->name->c_str()); return; } pendCA.push_back({c, symRef(y, l, c), dv, l}); } else if (c->mod->unconnDrive != T::Eof && pt->bits()) { sg->netKind = c->mod->unconnDrive == T::kw_pull1 ? T::kw_tri1 : T::kw_tri0; } }
    return; }
  if (p.dir == Dir::Ref || p.dir == Dir::ConstRef) { BX* b = bind(e, ps, pt); Signal* t; u32 lf, w; i64 ls; bool part; if (!sigRef(b, t, lf, ls, w, part)) { err(l, "ref port '%s' must be connected to a variable", y->name->c_str()); return; } if (!tyEquiv(b->ty, pt)) err(l, "ref port '%s' type mismatch", y->name->c_str()); link(sg, t, lf, ls, w, part); return; }
  BX* b = bind(e, ps, pt); if (p.dir == Dir::Out && opt.gen <= 2005 && regDriven(b, l)) return; if (p.dir == Dir::Out) { noteW(contW, b, l); BX* q = b; while (!q->k.empty()) q = q->k[0]; if (q->op == BO::Sig && q->sym && q->sym->isConst && q->sym->k == Symbol::Var) { err(l, "'%s' is a constant and cannot be connected to output port '%s'", q->sym->name->c_str(), y->name->c_str()); return; } }
  { Type *dt = p.dir == Dir::Out ? b->ty : pt, *st = p.dir == Dir::Out ? pt : b->ty; if ((p.dir == Dir::Out || p.dir == Dir::In) && !isArr && dt->k == Type::Enum && st->bits() && !tyEquiv(dt, st)) { err(l, "port '%s': cannot convert %s to %s without a cast", y->name->c_str(), tyName(st).c_str(), tyName(dt).c_str()); return; } }
  if (b->op == BO::TypeR || b->op == BO::ScopeR) { err(l, "invalid connection for port '%s'", y->name->c_str()); return; }
  if (isArr) {   // 인스턴스 배열: 연결을 나눠 가진다
    if (b->ty->k == Type::Fixed && b->ty->count() == c->connN && (pt->k != Type::Fixed || !tyEquiv(b->ty, pt))) { i64 i = b->ty->l <= b->ty->r ? b->ty->l + c->connIdx : b->ty->l - c->connIdx; b = sel(b, mkConst(Value::mkInt(32, (u64)i), tyInteger, l), l); }
    else if (b->ty->bits() && pt->bits() && b->ty->w != pt->w) { if (b->ty->w == pt->w * c->connN) b = partSel(b, (i64)(c->connN - 1 - c->connIdx) * pt->w, pt->w, l); else if (b->ty->w < pt->w * c->connN || b->ty->w % pt->w) err(l, "connection width does not match the instance array for port '%s'", y->name->c_str()); } }
  if (pt->aggr() != b->ty->aggr() && !(b->op == BO::Agg) && b->op != BO::Dollar) { err(l, "port '%s' of type %s cannot connect to %s", y->name->c_str(), tyName(pt).c_str(), tyName(b->ty).c_str()); return; }
  Signal* t = nullptr; u32 lf = 0, w = 0; i64 ls = 0; bool part = false; bool ref = sigRef(b, t, lf, ls, w, part);
  bool same = pt->bits() && b->ty->bits() ? pt->w == b->ty->w : tyEquiv(pt, b->ty) || (pt->k == Type::Fixed && b->ty->k == Type::Fixed && pt->count() == b->ty->count() && pt->el->bits() && b->ty->el->bits() && pt->el->w == b->ty->el->w && pt->el->four == b->ty->el->four);
  bool fourOk = pt->bits() ? pt->four == b->ty->four : true; Signal* rt = t; u32 rl = lf; i64 rs = ls; bool rp = part; if (ref && !rootOf(rt, rl, rs, rp)) ref = false;
  bool netActual = ref && (t->flags & SF_NET); auto outVal = [&]() { BX* v = symRef(y, l, c); return b->op == BO::Stream ? v : assignConv(v, b->ty, l, "port connection"); };
  if (rt == sg) return;
  if (mp) {   // 경로 지연은 모듈 안의 드라이버에만 붙으므로 바깥 net과 합치지 않는다
    if (netActual && same) { pendTran.push_back({c, symRef(y, l, c), b, l}); return; }
    if (p.dir == Dir::Out) { if (!ref && !isLv(b)) { err(l, "output port '%s' must be connected to a net or variable", y->name->c_str()); return; } pendCA.push_back({ps, b, outVal(), l}); return; } }
  Dir dir = p.dir; if (y->k == Symbol::Net && pt->bits() && b->ty->bits() && (dir == Dir::In ? !sg->drives.empty() : dir == Dir::Out && sg->drives.empty() && !same)) {   // 23.3.3.1: 안에서 구동하는 input, 안에서 구동하지 않는 output은 inout으로 본다
    bool nets = netActual; if (!ref && b->op == BO::Concat) { vector<BX*> ts; lvTargets(b, ts); nets = isLv(b); for (BX* x : ts) { Signal* q; u32 qf, qw; i64 ql; bool qp; if (!sigRef(x, q, qf, ql, qw, qp) || !(q->flags & SF_NET)) nets = false; } }
    if (nets) { warnAt(l, "%s port '%s' is coerced to inout", dir == Dir::In ? "input" : "output", y->name->c_str()); dir = Dir::InOut; } }
  if (dir == Dir::InOut) {
    if (sg->alias && netActual && same) { pendTran.push_back({c, symRef(y, l, c), b, l}); return; }   // module id(a, a): 같은 net에 연결이 둘
    if (!ref) {
      if (b->op == BO::Concat) { vector<BX*> ts; lvTargets(b, ts); u32 off = b->ty->w; bool ok = b->ty->w == pt->w; for (BX* x : ts) { off -= x->ty->w; Signal* q; u32 qf, qw; i64 ql; bool qp; if (ok && !mp && sigRef(x, q, qf, ql, qw, qp)) { Signal* r = q; rootOf(r, qf, ql, qp); if (!qp && r->ty->bits() && !r->alias) { link(r, sg, 0, off, x->ty->w, true); continue; } } pendTran.push_back({c, partSel(symRef(y, l, c), off, x->ty->w, l), x, l}); } return; }
      err(l, "inout port '%s' must be connected to a net", y->name->c_str()); return; }
    if (!netActual) { err(l, "inout port '%s' must be connected to a net, not a variable", y->name->c_str()); return; }
    if (!same) { if (pt->bits() && b->ty->bits()) { warnAt(l, "port '%s' expects %u bits but got %u", y->name->c_str(), pt->w, b->ty->w); u32 m = std::min(pt->w, b->ty->w); if (mp) pendTran.push_back({c, partSel(symRef(y, l, c), 0, m, l), partSel(b, 0, m, l), l}); else if (pt->w <= b->ty->w) link(sg, t, lf, ls, m, true); else if (!rp && !rt->alias && rt->ty->bits()) link(rt, sg, 0, 0, m, true); else pendTran.push_back({c, partSel(symRef(y, l, c), 0, m, l), partSel(b, 0, m, l), l}); return; } err(l, "inout port '%s' type mismatch", y->name->c_str()); return; }
    link(sg, t, lf, ls, w, part); return; }
  if (pt->bits() && b->ty->bits() && pt->w != b->ty->w && !(b->isConst && b->unsized) && !diag.noWarn) warnAt(l, "port '%s' expects %u bits but got %u", y->name->c_str(), pt->w, b->ty->w);
  bool icOk = opt.interconnect && opt.specify && !mp && same && pt->bits() && pt->four && b->ty->bits() && b->ty->four && !(ref && (rt->flags & SF_CONST));   // 포트 버퍼를 둘 수 있는 연결
  if (dir == Dir::In) {
    if (y->k == Symbol::Net && sg->netKind != T::kw_wire && sg->netKind != T::kw_tri) fourOk = false;
    bool drivenInside = !sg->drives.empty();
    if (icOk && y->k == Symbol::Net && plainConn(b) && (ref || (b->op == BO::Concat && isLv(b)))) { pendIc.push_back({c, symRef(y, l, c), b, l, y, assignConv(b, pt, l, "port connection")}); return; }
    if (ref && same && fourOk && (netActual || (!hasForce && !drivenInside)) && !(rt->flags & SF_CONST)) { link(sg, t, lf, ls, w, part); return; }
    pendCA.push_back({c, symRef(y, l, c), assignConv(b, pt, l, "port connection"), l}); return; }
  // 출력
  if (!ref && !isLv(b)) { err(l, "output port '%s' must be connected to a net or variable", y->name->c_str()); return; }
  if (icOk && plainConn(b) && (y->k == Symbol::Var || !sg->drives.empty())) {   // 버퍼는 한 방향이다. 바깥에서 값이 들어올 수 있는 연결(안에서 구동하지 않는 포트, 바깥 net에 다른 드라이버나 위쪽 포트가 있는 경우)은 전처럼 합친다
    bool one = true; vector<BX*> ts; lvTargets(b, ts); for (BX* x : ts) { Signal* g; u32 gf, gw; i64 gl; bool gp; BX* q = x; while (!q->k.empty()) q = q->k[0]; if (!sigRef(x, g, gf, gl, gw, gp) || q->op != BO::Sig || !q->sym || q->sym->isPort || (q->sym->k == Symbol::Net && q->sym->vd && q->sym->vd->netDelay)) { one = false; break; } if (nDrives(g, gf, gl, gw, gp) != 1) one = false; }
    if (one) { pendIc.push_back({ps, b, symRef(y, l, c), l, y, outVal()}); return; } }
  if (ref && same && fourOk) {
    bool okVar = !hasForce && !overlaps(t, lf, ls, w, part); if (okVar && rt != t) okVar = !overlaps(rt, rl, rs, w, rp) ; bool wk = rt->netKind == T::kw_wire || rt->netKind == T::kw_tri || rt->netKind == T::kw_uwire || rt->netKind == T::Eof;
    if (y->k == Symbol::Net && netActual) { link(sg, t, lf, ls, w, part); return; }
    if (y->k == Symbol::Var && okVar && wk && !(t->ty->aggr() && netActual && !pt->bits())) { bool wasNet = rt->flags & SF_NET; if (wasNet) { u32 n = pt->leaves; if (n == 1 && pt->bits()) { Value* q = leafValue(rt, rl); Value x = defVal(pt); if (!rp) *q = x; else { u64* ww = x.words(); wv::insert(q->words(), q->w, ww, pt->w, rs); } } } link(sg, t, lf, ls, w, part); return; }
    if (y->k == Symbol::Net && !netActual && okVar && sg->netKind == T::kw_wire) { link(sg, t, lf, ls, w, part); return; } }
  pendCA.push_back({ps, b, outVal(), l});
}
Value* leafValue(Signal* s, u32 leaf) { Value* v = &s->v; const Type* t = s->ty; while (t->aggr() && v->k == VK::Agg && (t->k == Type::Fixed || t->k == Type::Struct)) { if (t->k == Type::Fixed) { u32 n = t->el->leaves; v = &v->g->v[leaf / n]; leaf %= n; t = t->el; } else { size_t i = 0; while (i + 1 < t->f.size() && t->f[i + 1].off <= leaf) i++; leaf -= t->f[i].off; v = &v->g->v[i]; t = t->f[i].ty; } } return v; }

static bool usesForce(const Stmt* s) { if (!s) return false; if (s->k == SK::Force) return true; if (s->k == SK::RandSequence) { bool h = false; rsCodes(s, [&](Stmt* b) { h |= usesForce(b); }); return h; } if (usesForce(s->s1) || usesForce(s->s2)) return true; for (Stmt* b : s->body) if (usesForce(b)) return true; for (auto& c : s->cases) if (usesForce(c.body)) return true; return false; }
static void scanItems(const vector<Item*>& v, std::unordered_set<Atom>& used, bool& force) {
  for (Item* it : v) {
    if (it->k == IK::Inst) used.insert(it->name); if (it->k == IK::Bind && it->then_) used.insert(it->then_->name);
    if (it->body && usesForce(it->body)) force = true; if (it->fn) for (Stmt* s : it->fn->body) if (usesForce(s)) force = true;
    if (it->cls) for (Item* c : it->cls->items) if (c->fn) for (Stmt* s : c->fn->body) if (usesForce(s)) force = true;
    if (it->then_) scanItems({it->then_}, used, force); if (it->else_) scanItems({it->else_}, used, force); scanItems(it->items, used, force); for (auto& c : it->cases) if (c.body) scanItems({c.body}, used, force); if (it->mod) scanItems(it->mod->items, used, force); }
}
void Elab::runBinds() {
  std::function<void(const vector<Item*>&, Scope*)> go = [&](const vector<Item*>& v, Scope* s) { for (Item* it : v) if (it->k == IK::Bind && it->then_) {
    Expr* t = it->target; vector<Scope*> targets;
    if (t->k == EK::Ident && mods.count(t->name)) { for (Scope* i : vector<Scope*>(insts)) if (i->mod->name == t->name) { if (!it->list.empty()) { bool ok = false; for (Expr* e : it->list) { string h = hierName(i); const Atom n = e->name; if (h == *n || (h.size() > n->size() && h.compare(h.size() - n->size() - 1, string::npos, "." + *n) == 0)) ok = true; } if (!ok) continue; } targets.push_back(i); } }
    else { BX* b = bind(t, s ? s : tops.empty() ? unit : tops[0]); if (b->op == BO::ScopeR) targets.push_back(b->sc); else err(it->loc, "bind target not found"); }
    for (Scope* x : targets) { size_t k0 = x->kids.size(); instantiate(x, it->then_); (void)k0; } } };
  for (Scope* u : unitList) go(u->mod->items, nullptr); for (Scope* i : vector<Scope*>(insts)) go(i->mod->items, i);
}
void Elab::run() {
  gElab = this; for (ModuleDecl* u : pr.units) { Scope* q = mkScope(Scope::Unit, intern("$unit"), nullptr, nullptr, {}); q->mod = u; q->unitExp = u->unitExp; q->precExp = u->precExp; units[u] = q; unitList.push_back(q); } unit = unitList[0];
  if (!opt.timescale.empty()) { size_t p = opt.timescale.find('/'); ParseResult r{}; Parser ps({Token{}, Token{}}, r); defUnit = ps.timeLit({}, opt.timescale.substr(0, p)); defPrec = p == string::npos ? defUnit : ps.timeLit({}, opt.timescale.substr(p + 1)); for (Scope* u : unitList) if (!u->mod->hasTimescale) { u->unitExp = defUnit; u->precExp = defPrec; } }
  for (ModuleDecl* m : pr.modules) { auto& tab = m->kind == ModuleDecl::Package ? pkgDecls : mods; if (tab.count(m->name)) { if (!m->fromLib) err(m->loc, "'%s' is already defined (%s)", m->name->c_str(), locStr(tab[m->name]->loc).c_str()); continue; } tab[m->name] = m; }
  std::unordered_set<Atom> used; for (ModuleDecl* m : pr.modules) scanItems(m->items, used, hasForce); for (Scope* u : unitList) scanItems(u->mod->items, used, hasForce);
  if (Scope* sp = package(intern("std"), {})) for (Scope* u : unitList) u->stars.push_back({sp});
  for (Scope* u : unitList) { declareItems(u, u->mod->items); outOfBody(u, u->mod->items); }
  vector<ModuleDecl*> tp; if (!opt.tops.empty()) for (auto& n : opt.tops) { ModuleDecl* m = findModule(intern(n), {}); if (!m) { err({}, "top module '%s' not found", n.c_str()); return; } tp.push_back(m); }
  else for (ModuleDecl* m : pr.modules) if ((m->kind == ModuleDecl::Module || m->kind == ModuleDecl::Program) && !used.count(m->name) && !m->fromLib) { string np = noDefault(m); for (auto& [k, v] : opt.params) if (k == np || k == *m->name + "." + np) np.clear(); if (np.empty()) tp.push_back(m); else warnAt(m->loc, "'%s' is not a top level module: parameter '%s' has no default value", m->name->c_str(), np.c_str()); }
  bool anyMod = false; for (ModuleDecl* m : pr.modules) if (m->kind == ModuleDecl::Module || m->kind == ModuleDecl::Program) anyMod = true;
  if (tp.empty() && anyMod) { err({}, "no top level module found"); return; }
  for (ModuleDecl* m : tp) { m->isTop = true; Scope* s = makeInst(m, m->name, nullptr, nullptr, m->loc, true); tops.push_back(s); }
  for (Scope* s : vector<Scope*>(tops)) fillInst(s, nullptr, s->loc);
  runBinds();
  for (auto& [n, d] : pkgDecls) package(n, d->loc);
  { std::function<void(Scope*)> dp = [&](Scope* s) { for (auto& d : s->defparams) { if (!*d.used) lateDefparam(d); if (!*d.used) { if (d.path.size() == 1 || *d.found) err(d.loc, "defparam: parameter '%s' not found", d.path.back().first->c_str()); else warnAt(d.loc, "defparam target not found"); } } for (size_t i = 0; i < s->kids.size(); i++) if (s->kids[i]->k != Scope::Class) dp(s->kids[i]); }; for (Scope* s : tops) dp(s); }
  for (auto& [s, it] : elabTasks) elabTask(s, it);
  if (diag.errors) return;
  for (auto& s : pkgOrder) resolveAll(s); for (Scope* u : unitList) resolveAll(u); for (Scope* s : tops) resolveAll(s);
  if (diag.errors) return;
  for (Scope* s : tops) scanDrives(s);
  for (Scope* s : tops) connect(s);
  if (diag.errors) return;
  minPrec = 100; for (Scope* u : unitList) if (u->mod->hasTimescale) minPrec = std::min(minPrec, u->precExp); for (Scope* s : insts) minPrec = std::min(minPrec, s->precExp); for (Scope* s : pkgOrder) if (s->mod->hasTimescale) minPrec = std::min(minPrec, s->precExp); if (minPrec == 100) minPrec = 0; sim.prec = minPrec;
  for (auto& c : pendCA) { contAssign(c.s, c.l, c.r, nullptr, T::Eof, T::Eof, c.loc); if (c.mp) cas.back()->mp = c.mp; }
  for (auto& c : pendIc) if (!icNode(c)) contAssign(c.s, c.l, c.alt, nullptr, T::Eof, T::Eof, c.loc);
  for (auto& c : pendTran) tran(c.s, c.l, c.r, nullptr, T::kw_tran, c.loc, true);
  for (Scope* s : pkgOrder) bindBodies(s); for (Scope* u : unitList) bindBodies(u); for (Scope* s : tops) bindBodies(s);
  size_t ci = 0; while (ci < classes.size() || !fnQueue.empty()) { if (ci < classes.size()) { queueBodies(classes[ci++]); continue; } FuncInfo* f = fnQueue.back(); fnQueue.pop_back(); try { compileFn(f); } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; } }
  for (Symbol* y : ifaceGen) if (y->specs->empty()) {   // 쓰이지 않은 interface class도 이름 충돌은 기본값으로 검사한다
    bool all = true; for (VarDecl* p : y->cdecl->params) all &= p->isLocalParam || p->init || p->typeInit; if (!all) continue; if (ClassType* c = specialize(y, nullptr, y->sc, y->loc)) { layout(c); ifaceConflicts(c); } }
  for (Symbol* y : fwdTypes) if (y->k == Symbol::FwdType) err(y->loc, "type '%s' is declared forward but never defined", y->name->c_str());   // 6.18
  checkMixed(); if (diag.errors) return;
  finishNets();
}
void Elab::elabTask(Scope* s, Item* it) {
  const string& n = *it->target->name; size_t i0 = 0; if (n == "$static_assert") { }
  if (n == "$fatal" && !it->target->a.empty()) i0 = 1; string msg; if (it->target->a.size() > i0) { vector<Expr*> a(it->target->a.begin() + i0, it->target->a.end()); msg = constFormat(a, s); }
  const char* k = n == "$error" ? "error" : n == "$fatal" ? "fatal" : n == "$warning" ? "warning" : "info"; fflush(stdout); fprintf(stderr, "%s: %s: %s (%s)\n", locStr(it->loc).c_str(), k, msg.c_str(), hierName(s).c_str()); if (n == "$error" || n == "$fatal") diag.errors++;
}
