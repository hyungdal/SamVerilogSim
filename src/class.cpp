// 클래스: 특수화, 상속과 멤버 배치, 가상 함수표, 생성자, 객체 생성 (IEEE 1800-2017 8장)
#include "sys.h"
using namespace ast;

static const Atom aNew = intern("new");
static FuncDecl* ownNew(ClassDecl* d) { for (Item* it : d->items) if (it->k == IK::Func && it->fn->name == aNew) return it->fn; return nullptr; }
static void implicitNew(ClassDecl* d) {   // 생성자가 없으면 super.new()와 속성 초기화를 할 빈 생성자를 만든다 (8.7)
  if (d->isInterface || ownNew(d)) return; bool need = d->base != nullptr; for (Item* it : d->items) if (it->k == IK::Var && it->var->init && !it->var->isStatic && !it->var->isParam) need = true;
  if (!need) return; FuncDecl* f = new FuncDecl; f->name = aNew; f->loc = d->loc; f->life = 2; f->cls = d; Item* it = new Item; it->k = IK::Func; it->loc = d->loc; it->name = aNew; it->fn = f; d->items.push_back(it);
}
static string valKey(const Value& v) {
  if (v.k == VK::Int) { string s = std::to_string(v.w) + "'"; for (u32 i = 0; i < 2 * nW(v.w); i++) s += strf("%llx,", (unsigned long long)v.words()[i]); return s; }
  if (v.k == VK::Real) return strf("%a", v.r); if (v.k == VK::Str) return strf("%zu\"", v.str().size()) + v.str(); if (v.k == VK::Agg) { string s = "{"; for (size_t i = 0; i < v.g->size(); i++) s += valKey(v.g->at(i)) + ";"; return s + "}"; } return "?";
}
ClassType* Elab::specialize(Symbol* y, const vector<ParamArg>* args, Scope* from, SrcLoc l) {
  ClassDecl* d = y->cdecl; bool has = false; for (VarDecl* p : d->params) if (!p->isLocalParam) has = true;
  if (!args || args->empty()) for (Scope* c = from; c && has; c = c->lex) if (c->k == Scope::Class && c->cls->sym == y) return c->cls;   // 클래스 안에서 이름만 쓰면 지금의 특수화를 가리킨다 (8.25)
  if (args && !args->empty() && !has) { err(l, "class '%s' has no parameters", y->name->c_str()); return nullptr; }
  if (d->params.empty()) { auto f = y->specs->find(""); if (f != y->specs->end()) return f->second; }
  static int depth = 0; struct D { D() { depth++; } ~D() { depth--; } } guard; if (depth > 200) { err(l, "specialization of class '%s' does not end", y->name->c_str()); throw CompileError{}; }
  implicitNew(d); ClassType* c = new ClassType; c->name = y->name; c->decl = d; c->sym = y; c->isVirtual = d->isVirtual || d->isInterface; c->specName = *y->name;
  Scope* s = mkScope(Scope::Class, y->name, y->sc, y->sc, d->loc); y->sc->kids.pop_back(); s->cls = c; s->mod = y->sc->mod; c->scope = s; c->ty = new Type; c->ty->k = Type::Class; c->ty->cls = c; c->ty->w = 0; c->ty->four = false; c->layout = 1;
  string key;
  if (!d->params.empty()) {
    vector<Symbol*> ps; for (VarDecl* p : d->params) { declareVar(s, p, nullptr); Symbol* q = s->syms[p->name]; if (!p->isLocalParam) ps.push_back(q); }
    size_t pos = 0; if (args) for (auto& a : *args) { Symbol* q = nullptr; if (a.name) { for (Symbol* z : ps) if (z->name == a.name) q = z; if (!q) { err(a.loc, "class '%s' has no parameter '%s'", y->name->c_str(), a.name->c_str()); continue; } } else { if (pos >= ps.size()) { if (a.e) err(a.loc, "too many parameters for class '%s'", y->name->c_str()); break; } q = ps[pos++]; } if (a.e) { q->hasOvr = true; q->ovrE = a.e; q->ovrSc = from; } }
    string nm; for (Symbol* q : ps) { if (!q->hasOvr && !q->vd->init && !q->vd->typeInit) { err(l, "parameter '%s' of class '%s' has no value", q->name->c_str(), y->name->c_str()); throw CompileError{}; }
      resolve(q); key += q->vd->isTypeParam ? "T" + tyKey(q->ty) : "V" + tyKey(q->ty) + valKey(q->val); key += "|"; nm += (nm.empty() ? "" : ",") + (q->vd->isTypeParam ? tyName(q->ty) : q->val.k == VK::Int ? wv::dec(q->val.words(), q->val.w, q->ty->sg) : q->val.k == VK::Str ? "\"" + q->val.str() + "\"" : fmtP(q->val, q->ty)); }
    c->specName += "#(" + nm + ")"; auto f = y->specs->find(key); if (f != y->specs->end()) { delete c->ty; delete c; return f->second; } }
  for (Scope* q = from; q; q = q->lex) if (q->k == Scope::Class) { c->depth = q->cls->depth + (q->cls->sym == y); break; } if (c->depth > 100) { err(l, "specialization of class '%s' does not end", y->name->c_str()); diag.maxErrors = 1; throw CompileError{}; }
  static int ids = 0; c->id = ++ids; (*y->specs)[key] = c; classes.push_back(c);
  for (Item* it : d->items) {
    if (it->k == IK::Var && !it->var->isParam) { VarDecl* v = it->var; enumsIn(s, v->type); Symbol* p = declare(s, Symbol::Prop, v->name, v->loc); p->vd = v; p->cls = c; p->isStatic = v->isStatic; p->isConst = v->isConst; p->isLocalAcc = v->isLocal; p->isProt = v->isProt; continue; }
    declareItem(s, it); if (it->k == IK::Func) { Symbol* f = s->syms[it->fn->name]; if (f->k == Symbol::Func && f->fn->decl == it->fn) { f->fn->cls = c; f->cls = c; if (it->fn->life == 1) err(it->loc, "method '%s' of a class cannot have static lifetime", f->name->c_str()); if (f->name == aNew) f->fn->isCtor = true; } }
    if (it->k == IK::Class && s->syms.count(it->name)) s->syms[it->name]->cls = c; }
  c->layout = 0; return c;
}
void Elab::layout(ClassType* c) {
  if (c->layout) return; c->layout = 1; ClassDecl* d = c->decl; Scope* s = c->scope; vector<TypeSpec*> ifs = d->implements; TypeSpec* bs = d->base; if (d->isInterface && bs) { ifs.insert(ifs.begin(), bs); bs = nullptr; }
  auto cls = [&](TypeSpec* t) -> ClassType* { Type* b = type(t, s); if (!b || b->k != Type::Class) { err(t->loc, "'%s' does not name a class", b ? tyName(b).c_str() : "?"); throw CompileError{}; } if (b->cls->layout == 0) layout(b->cls); if (b->cls->layout == 1) { err(t->loc, "class '%s' is derived from itself", c->name->c_str()); throw CompileError{}; } return b->cls; };
  if (bs) { ClassType* b = cls(bs); if (b->decl->isInterface) err(bs->loc, "class '%s' must use 'implements' with interface class '%s'", c->name->c_str(), b->name->c_str()); else if (b->decl->isFinal) err(bs->loc, "final class '%s' cannot be extended", b->name->c_str()); c->base = b; c->props = b->props; c->vt = b->vt; c->vidx = b->vidx; c->cons = b->cons; }
  for (TypeSpec* t : ifs) { ClassType* i = cls(t); if (!i->decl->isInterface) { err(t->loc, "'%s' is not an interface class", i->name->c_str()); continue; } c->ifaces.push_back(i); }
  for (Symbol* y : s->order) {
    if (y->k == Symbol::Prop && !y->isStatic) { y->idx = (u32)c->props.size(); c->props.push_back(y); }
    if (y->k == Symbol::Specparam && y->item && y->item->k == IK::Constraint) {   // 같은 이름의 제약은 기반 클래스의 것을 바꾼다 (18.5.2)
      ConstraintInfo ci{y->name, y->item->cons, s, c, (int)c->cons.size(), y->item->cons->isStatic}; for (auto& o : c->cons) if (o.name == y->name) ci.idx = o.idx; if (ci.idx < (int)c->cons.size()) c->cons[(size_t)ci.idx] = ci; else c->cons.push_back(ci); continue; }
    if (y->k != Symbol::Func) continue; FuncInfo* f = y->fn; if (f->isCtor) { c->ctor = f; if (f->isVirtual || f->isStatic) err(y->loc, "a constructor cannot be %s", f->isStatic ? "static" : "virtual"); continue; }
    auto v = c->vidx.find(f->name); if (f->isStatic) { if (v != c->vidx.end()) err(y->loc, "static method '%s' cannot override a virtual method", f->name->c_str()); if (f->isVirtual) err(y->loc, "a static method cannot be virtual"); continue; }
    if (v != c->vidx.end()) { f->isVirtual = true; f->vidx = v->second; if (c->vt[v->second]->decl->isFinal) err(y->loc, "final method '%s' cannot be overridden", f->name->c_str()); c->vt[v->second] = f; } else if (f->isVirtual) { f->vidx = (int)c->vt.size(); c->vidx[f->name] = f->vidx; c->vt.push_back(f); } }
  c->layout = 2;
}
void Elab::checkOverride(FuncInfo* f, FuncInfo* b) {   // 재정의한 가상 메서드는 인자와 반환 형이 같아야 한다 (8.20)
  sig(f); sig(b); SrcLoc l = f->decl->loc; if (f->isTask != b->isTask) { err(l, "'%s' overrides a %s with a %s", f->name->c_str(), b->isTask ? "task" : "function", f->isTask ? "task" : "function"); return; }
  if (f->args.size() != b->args.size()) { err(l, "'%s' has %zu arguments but the virtual method it overrides has %zu (%s)", f->name->c_str(), f->args.size(), b->args.size(), locStr(b->decl->loc).c_str()); return; }
  for (size_t i = 0; i < f->args.size(); i++) if (f->args[i].dir != b->args[i].dir || !tyEquiv(f->args[i].ty, b->args[i].ty)) { if (f->args[i].ty->k == Type::Untyped || b->args[i].ty->k == Type::Untyped) continue; err(l, "argument '%s' of '%s' differs from the virtual method it overrides (%s)", f->args[i].name->c_str(), f->name->c_str(), locStr(b->decl->loc).c_str()); }
  if (!f->isTask && !tyEquiv(f->ret, b->ret) && !(f->ret->k == Type::Class && b->ret->k == Type::Class && isSub(f->ret->cls, b->ret->cls))) err(l, "return type of '%s' differs from the virtual method it overrides (%s)", f->name->c_str(), locStr(b->decl->loc).c_str());
}
void Elab::queueBodies(ClassType* c) {
  if (c->bodies) return; c->bodies = true; layout(c); if (c->base) queueBodies(c->base); Scope* s = c->scope;
  for (size_t i = 0; i < s->order.size(); i++) { Symbol* y = s->order[i]; try {
    if (y->k == Symbol::Prop) { resolve(y); if (y->ty->k == Type::Void) err(y->loc, "property '%s' has void type", y->name->c_str()); } else if (y->k == Symbol::TypeS || y->k == Symbol::Param) resolve(y);
    else if (y->k == Symbol::ClassS && y->cdecl->params.empty()) { ClassType* n = specialize(y, nullptr, s, y->loc); if (n) queueBodies(n); }
    else if (y->k == Symbol::Func) { FuncInfo* f = y->fn; if (f->vidx >= 0 && c->base && f->vidx < (int)c->base->vt.size()) checkOverride(f, c->base->vt[(size_t)f->vidx]); if (f->decl->isPure && !c->isVirtual) err(y->loc, "pure virtual method '%s' is only allowed in a virtual class", f->name->c_str()); need(f); }
  } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; } }
  randChecks(c);
  if (!c->isVirtual) for (FuncInfo* f : c->vt) if (f->decl->isPure && f->cls != c) err(c->decl->loc, "class '%s' must implement pure virtual method '%s'", c->name->c_str(), f->name->c_str());
  std::function<void(ClassType*)> req = [&](ClassType* i) { if (i->layout == 0) layout(i); for (ClassType* b : i->ifaces) req(b); for (FuncInfo* f : i->vt) { auto v = c->vidx.find(f->name); if (v == c->vidx.end()) err(c->decl->loc, "class '%s' must implement method '%s' of interface class '%s'", c->name->c_str(), f->name->c_str(), i->name->c_str()); else checkOverride(c->vt[v->second], f); } };
  if (!c->decl->isInterface) for (ClassType* i : c->ifaces) req(i); else ifaceConflicts(c);
}
void Elab::ifaceConflicts(ClassType* c) {   // 여러 interface class에서 물려받은 이름이 부딪치면 여기서 다시 선언해야 한다 (8.26.6)
  std::map<Atom, std::pair<Symbol*, ClassType*>> seen;
  std::function<void(ClassType*, ClassType*)> go = [&](ClassType* i, ClassType* top) {
    if (i->layout == 0) layout(i);
    for (Symbol* y : i->scope->order) {
      if (y->k != Symbol::Func && y->k != Symbol::TypeS && y->k != Symbol::Param) continue; auto own = c->scope->syms.find(y->name); bool mine = own != c->scope->syms.end();
      if (y->k == Symbol::Func) { if (mine && own->second->k == Symbol::Func) { checkOverride(own->second->fn, y->fn); continue; } }
      if (mine) continue; auto [it, fresh] = seen.try_emplace(y->name, y, top); Symbol* o = it->second.first; if (fresh || o == y || it->second.second == top) continue;
      if (y->k == Symbol::Func && o->k == Symbol::Func) { FuncInfo *f = sig(o->fn), *g = sig(y->fn); bool same = f->isTask == g->isTask && f->args.size() == g->args.size() && (f->isTask || tyEquiv(f->ret, g->ret)); for (size_t k = 0; same && k < f->args.size(); k++) same = f->args[k].dir == g->args[k].dir && tyEquiv(f->args[k].ty, g->args[k].ty);
        if (!same) err(c->decl->loc, "interface class '%s' inherits different versions of method '%s' from '%s' and '%s'", c->name->c_str(), y->name->c_str(), it->second.second->specName.c_str(), top->specName.c_str()); continue; }
      err(c->decl->loc, "interface class '%s' inherits '%s' from both '%s' and '%s' and must declare it again", c->name->c_str(), y->name->c_str(), it->second.second->specName.c_str(), top->specName.c_str()); }
    for (ClassType* b : i->ifaces) go(b, top); };
  for (ClassType* i : c->ifaces) go(i, i);
}
FuncInfo* Elab::findFunc(ClassType* c, Atom n) { Symbol* y = findMember(c, n); return y && y->k == Symbol::Func ? y->fn : nullptr; }
bool Elab::isSub(const ClassType* a, const ClassType* b) {
  for (; a; a = a->base) { if (a == b) return true; if (a->layout == 0) layout(const_cast<ClassType*>(a)); for (ClassType* i : a->ifaces) if (isSub(i, b)) return true; } return false;
}

// ---------------------------------------------------------------- 생성자와 객체
static Expr* superNew(Stmt* s) { if (!s || s->k != SK::Expr || !s->e) return nullptr; Expr* e = s->e; Expr* c = e->k == EK::Call ? e->a[0] : e; return c && c->k == EK::Member && c->name == aNew && c->a[0]->k == EK::Super ? e : nullptr; }
bool Elab::isSuperNew(Stmt* s) { return superNew(s) != nullptr; }
void Elab::ctorPrologue(CodeGen& g, FuncInfo* f) {   // 기반 생성자를 먼저 부르고, 이 클래스의 속성을 선언 순서대로 초기화한다 (8.7)
  ClassType* c = f->cls; if (c->layout == 0) layout(c); SrcLoc l = f->decl->loc; Expr* e = f->decl->body.empty() ? nullptr : superNew(f->decl->body[0]);
  if (c->base) { if (c->base->layout == 0) layout(c->base); if (FuncInfo* b = c->base->ctor) checkAccess(b->decl->isLocal, false, b->cls, "new", c->scope, l); }
  if (e || c->base) {
    if (!e || e->k != EK::Call) { Expr* q = new Expr; q->k = EK::Super; q->loc = l; Expr* m = new Expr; m->k = EK::Member; m->loc = l; m->name = aNew; m->a = {q}; Expr* n = new Expr; n->k = EK::Call; n->loc = l; n->a = {m}; if (!e) for (Expr* a : c->decl->baseArgs) n->a.push_back(a); e = n; } else if (c->decl->hasBaseArgs) err(l, "super.new() cannot be called when the 'extends' clause has arguments");
    callStmt(g, e, false); }
  for (Symbol* y : c->scope->order) if (y->k == Symbol::Prop && !y->isStatic && y->vd->init) { try { resolve(y); BX* t = mk(BO::This, c->ty, y->loc); BX* b = mk(BO::Prop, y->ty, y->loc, {t}); b->n = y->idx; b->sym = y; assignBX(g, b, assignConv(bind(y->vd->init, c->scope, y->ty), y->ty, y->loc, "initialization"), y->loc); } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; } }
}
ClassObj* newObj(ClassType* c) {
  if (!c->initReady) { for (Symbol* y : c->props) { gElab->resolve(y); c->propInit.push_back(y->ty->k == Type::Event || y->ty->aggr() ? Value() : defVal(y->ty)); } c->initReady = true; }
  ClassObj* o = new ClassObj; o->otype = OT_CLASS; o->cls = c; o->id = ++c->objSeq; o->p = c->propInit; for (size_t i = 0; i < o->p.size(); i++) if (o->p[i].k == VK::None) o->p[i] = defVal(c->props[i]->ty); return o;
}
void NewEx::evv(Frame* f, Value& o) {
  ClassObj* n = newObj(cls); n->rng = rngFork(); Value h = Value::mkObj(n);   // 새 객체의 난수 상태는 만든 스레드의 다음 난수로 정한다 (18.14.3)
  if (ctor) { FuncInfo* t; Frame* c = ctor->enter(f, t, (ClassObj*)h.o); callFunction(t, c); ctor->leave(f, c, t); release(c); } o = std::move(h);
}
void NewCopyEx::evv(Frame* f, Value& o) {   // 얕은 복사: 속성과 난수 상태(RNG, rand_mode, constraint_mode)는 복사하고 핸들은 같은 객체를 가리킨다 (8.12)
  Value v; const Value* p = e->evp(f, v); if (p->k != VK::Obj || !p->o) nullDeref({}); ClassObj* s = (ClassObj*)p->o; ClassObj* c = new ClassObj; c->otype = OT_CLASS; c->cls = s->cls; c->id = ++s->cls->objSeq; c->p = s->p; c->rng = s->rng; if (s->rs) c->rs = new RandState(*s->rs); if (s->native) { c->native = s->native; ((Obj*)c->native)->ref++; } o = Value::mkObj(c);
}
