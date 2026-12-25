// 식의 이름과 타입 결정 (AST -> BX)
#include "elab.h"
#include <cmath>
using namespace ast;

BX* Elab::mk(BO op, Type* t, SrcLoc l, vector<BX*> k) { BX* b = new BX; b->op = op; b->ty = t; b->loc = l; b->k = std::move(k); return b; }
BX* Elab::mkConst(Value v, Type* t, SrcLoc l) { BX* b = mk(BO::Const, t, l); b->cv = std::move(v); b->isConst = true; return b; }
BX* Elab::fold(BX* b) {   // 피연산자가 모두 상수면 자기 폭에서의 값을 구해 둔다. 식 구조는 남는다.
  for (BX* k : b->k) if (!k->isConst) return b;
  if (b->ty->k == Type::Void || b->isConst) return b;
  Value v; lower(b)->evv(nullptr, v); b->cv = std::move(v); b->isConst = true; return b;
}
BX* Elab::bindC(Expr* e, Scope* s, Type* want) { constOnly++; BX* b; try { b = bind(e, s, want); } catch (...) { constOnly--; throw; } constOnly--; return b; }
Value Elab::evalConst(BX* b) { return b->isConst ? b->cv : Value(); }
Value Elab::constVal(Expr* e, Scope* s, Type* want) {
  BX* b = bindC(e, s, want); if (want) b = assignConv(b, want, e->loc);
  if (!b->isConst) { err(e->loc, "expression must be constant"); return want ? defVal(want) : Value::mkInt(32, 1); } return b->cv;
}
i64 Elab::constInt(Expr* e, Scope* s) {
  BX* b = bindC(e, s); if (!b->isConst) { err(e->loc, "expression must be constant"); return 0; }
  if (b->ty->isReal()) return (i64)std::llround(b->cv.r);
  if (!b->ty->bits()) { err(e->loc, "constant integer expected"); return 0; }
  if (b->cv.hasX()) { err(e->loc, "constant expression contains x or z"); return 0; } return b->cv.toI64(b->ty->sg);
}

// ---------------------------------------------------------------- 리터럴
BX* Elab::bindNumber(Expr* e, bool) {
  if (e->cache) return (BX*)e->cache;
  const string& t = *e->name; BX* b;
  if (t[0] != '\'') {   // 크기 없는 10진수
    u32 w = 32; if (t.size() > 9) { u32 bw = (u32)(t.size() * 10 / 3 + 8); u64* tmp = WTMP(bw); wv::fromDec(tmp, bw, t.data(), t.size()); u32 top = 0; for (u32 i = 0; i < bw; i++) if (wv::bit(tmp, bw, i).a) top = i + 1; if (top >= 32) w = top + 1; if (top == 32 && opt.gen < 2005) w = 32; }
    u64* v = WTMP(w); wv::fromDec(v, w, t.data(), t.size()); b = mkConst(Value::mkWide(w, v), w == 32 ? tyInt : tyBits(w, true, false), e->loc); b->unsized = true; b->isLit = true; }
  else if (strchr("01xz", t[1]) && t.size() == 2) { b = mk(BO::Unbased, tyLogic, e->loc); b->n = t[1] == '0' ? 0 : t[1] == '1' ? 1 : t[1] == 'z' ? 2 : 3; b->isConst = true; b->cv = Value::mkInt(1, t[1] == '1' || t[1] == 'x', t[1] == 'x' || t[1] == 'z'); b->unsized = true; b->isLit = true; }
  else {
    size_t p = 1; bool sg = false; if (t[p] == 's') { sg = true; p++; } char base = t[p++]; string d = t.substr(p); u64 w = 32; bool uns = !e->aux;
    if (e->aux) { w = e->aux->size() > 8 ? 1ull << 30 : strtoull(e->aux->c_str(), nullptr, 10); if (w == 0) { err(e->loc, "zero size in a sized constant"); w = 1; } if (w > 1u << 24) { err(e->loc, "constant is too wide"); w = 1; } }
    else if (base != 'd') { u32 bits = base == 'b' ? 1 : base == 'o' ? 3 : 4; size_t z = 0; while (z < d.size() && d[z] == '0') z++; u64 need = (d.size() - z) * bits; if (need && z < d.size() && isxdigit((u8)d[z])) { int v = d[z] <= '9' ? d[z] - '0' : tolower(d[z]) - 'a' + 10; need -= bits - (v ? 32 - __builtin_clz(v) : 0); } if (need > 32) w = need; }
    else if (d.size() > 9) { u32 bw = (u32)(d.size() * 10 / 3 + 8); u64* tmp = WTMP(bw); wv::fromDec(tmp, bw, d.data(), d.size()); u32 top = 0; for (u32 i = 0; i < bw; i++) if (wv::bit(tmp, bw, i).a) top = i + 1; if (top > 32) w = top; }
    vector<u64> v(nW((u32)w) * 2); if (!parseBased(d, base, (u32)w, true, v.data())) err(e->loc, "invalid digits in number '%s'", t.c_str());
    b = mkConst(Value::mkWide((u32)w, v.data()), tyBits((u32)w, sg, true), e->loc); b->unsized = uns; b->isLit = true; }
  e->cache = b; return b;
}
static BX* strConst(Elab* el, const string& s, SrcLoc l) {
  u32 w = std::max<u32>(8, (u32)s.size() * 8); vector<u64> v(nW(w) * 2); for (size_t i = 0; i < s.size(); i++) { u32 bit = (u32)(s.size() - 1 - i) * 8; v[bit / 64] |= (u64)(u8)s[i] << (bit % 64); }
  BX* b = el->mkConst(Value::mkWide(w, v.data()), tyBits(w, false, false), l); b->name = intern(s); b->isLit = true; return b;
}
bool Elab::isStrLit(BX* b) {
  if (b->ty->k == Type::Str) return true; if (b->op == BO::Const) return b->name != nullptr; if (b->op == BO::Concat || b->op == BO::Repl) { if (b->k.empty()) return false; for (BX* k : b->k) if (!isStrLit(k)) return false; return true; }
  if (b->op == BO::Cond) return isStrLit(b->k[1]) && isStrLit(b->k[2]); return false;
}
bool Elab::pure(BX* b) {
  switch (b->op) { case BO::Call: case BO::Sys: case BO::Method: case BO::New: case BO::NewArr: case BO::NewCopy: case BO::AssignE: case BO::IncDec: case BO::Randomize: return false; default: break; }
  for (BX* k : b->k) if (k && !pure(k)) return false; return true;
}

// ---------------------------------------------------------------- 이름
BX* Elab::thisRef(Scope* s, SrcLoc l) {
  for (Scope* c = s; c; c = c->lex) {
    if (c->k == Scope::Func && c->fn && c->fn->isStatic) { err(l, "static method cannot use 'this' or non-static members"); throw CompileError{}; }
    if (c->k == Scope::Class) { if (noThis) { err(l, "a static property initializer cannot use 'this' or non-static members"); throw CompileError{}; } if (c->cls->layout == 0) layout(c->cls); return mk(BO::This, c->cls->ty, l); } }
  err(l, "'this' is only allowed inside a class"); throw CompileError{};
}
Scope* Elab::ifProto(Type* t) {
  if (t->ifScope) return t->ifScope;
  for (Scope* i : insts) if (i->mod == t->ifc) return t->ifScope = i;
  Scope* p = makeInst(t->ifc, t->ifc->name, nullptr, nullptr, t->ifc->loc, false); insts.pop_back(); fillInst(p, nullptr, t->ifc->loc); return t->ifScope = p;
}
BX* Elab::symRef(Symbol* y, SrcLoc l, Scope* from) {
  switch (y->k) {
    case Symbol::Param: case Symbol::Specparam: case Symbol::Genvar: case Symbol::EnumC: {
      if (noSpec && y->vd && y->vd->isSpec) { err(l, "specparam '%s' cannot be used in a parameter or a generate condition", y->name->c_str()); throw CompileError{}; }
      resolve(y); if (y->vd && y->vd->isTypeParam) return mk(BO::TypeR, y->ty, l);
      if (y->k == Symbol::Genvar && !y->hasOvr) { err(l, "genvar '%s' is used outside its loop", y->name->c_str()); throw CompileError{}; }
      if (y->k == Symbol::Specparam && y->item) { BX* b = mk(BO::ModR, tyVoid, l); b->sym = y; return b; }
      BX* b = mkConst(y->val, y->ty, l); b->unsized = y->unsizedParam; b->sym = y; if (y->k == Symbol::Param && y->isConst) b->flag2 = true; if (y->strLit) { b->name = y->strLit; b->isLit = true; } return b; }   // flag2: '$' 값의 파라미터
    case Symbol::Var: case Symbol::Net: { if (y->alias) return y->alias; resolve(y); BX* b = mk(BO::Sig, y->ty, l); b->sig = y->sig; b->sym = y; return b; }
    case Symbol::Local: { if (y->alias) return y->alias; resolve(y); BX* b = mk(BO::Local, y->ty, l); b->sym = y; return b; }
    case Symbol::Prop: {
      resolve(y); if (y->sig) { BX* b = mk(BO::Sig, y->ty, l); b->sig = y->sig; b->sym = y; return b; }
      BX* t = thisRef(from, l); if (!isSub(t->ty->cls, y->cls)) { err(l, "'%s' is a member of another class and needs an object", y->name->c_str()); throw CompileError{}; }
      if (y->isLocalAcc && t->ty->cls != y->cls) { bool nested = false; for (Scope* c = from; c; c = c->lex) if (c->k == Scope::Class && c->cls == y->cls) nested = true; if (!nested) err(l, "'%s' is local to class '%s'", y->name->c_str(), y->cls->name->c_str()); }
      BX* b = mk(BO::Prop, y->ty, l, {t}); b->n = y->idx; b->sym = y; return b; }
    case Symbol::Func: { BX* b = mk(BO::Func, tyVoid, l); b->fn = y->fn; b->sym = y; if (y->fn->cls && !y->fn->isStatic && !y->fn->isCtor) b->k = {thisRef(from, l)}; return b; }
    case Symbol::ScopeS: { BX* b = mk(BO::ScopeR, tyVoid, l); b->sc = y->scope; b->sym = y; b->name = y->viaModport; return b; }
    case Symbol::ScopeArr: { BX* b = mk(BO::ScopeR, tyVoid, l); b->sym = y; return b; }
    case Symbol::TypeS: case Symbol::NetType: resolve(y); return mk(BO::TypeR, y->ty, l);
    case Symbol::ClassS: { ClassType* c = specialize(y, nullptr, from, l); if (!c) throw CompileError{}; return mk(BO::TypeR, c->ty, l); }
    case Symbol::CoverG: return mk(BO::TypeR, covergroupType(y), l);
    case Symbol::Clocking: { BX* b = mk(BO::Clk, tyEvent, l); b->sym = y; return b; }
    case Symbol::ClockVar: return bindClkVar(y, nullptr, l);
    case Symbol::FwdType: err(l, "'%s' is declared but not defined", y->name->c_str()); throw CompileError{};
    default: { BX* b = mk(BO::ModR, tyVoid, l); b->sym = y; return b; }
  }
}
BX* Elab::nameRef(Expr* e, Scope* s) {   // 이름, 멤버, 스코프 참조. 함수나 스코프 자체를 돌려줄 수도 있다.
  switch (e->k) {
    case EK::Ident: {
      const string& n = *e->name;
      if (n == "$unit") { BX* b = mk(BO::ScopeR, tyVoid, e->loc); b->sc = unitOf(s); return b; }
      if (n == "$root") { BX* b = mk(BO::ScopeR, tyVoid, e->loc); b->flag = true; return b; }
      Symbol* y = find(s, e->name, true, e->loc);
      if (!y && n == "index" && !withIx.empty()) { warnAt(e->loc, "'index' without an iterator name is an Icarus extension; use 'item.index'"); return withIx.back(); }
      if (!y) { err(e->loc, "'%s' is not declared", n.c_str()); throw CompileError{}; }
      if (e->params) { if (y->k != Symbol::ClassS) { err(e->loc, "'%s' is not a parameterized class", n.c_str()); throw CompileError{}; } ClassType* c = specialize(y, e->params, s, e->loc); if (!c) throw CompileError{}; return mk(BO::TypeR, c->ty, e->loc); }
      if (y->k == Symbol::Let) return expandLet(y, nullptr, s);
      return symRef(y, e->loc, s); }
    case EK::Scope: {
      if (e->a[0]->k == EK::Ident && *e->a[0]->name == "std" && !find(s, e->a[0]->name)) { }
      Symbol* y = scopedLookup(e, s, false); if (!y) throw CompileError{};
      if (y->k == Symbol::ClassS && e->params) { ClassType* c = specialize(y, e->params, s, e->loc); if (!c) throw CompileError{}; return mk(BO::TypeR, c->ty, e->loc); }
      if (y->k == Symbol::Let) return expandLet(y, nullptr, s);
      if (y->k == Symbol::Func && y->fn->cls && !y->fn->isStatic) { BX* b = mk(BO::Func, tyVoid, e->loc); b->fn = y->fn; b->sym = y; if (!y->fn->isCtor) { b->k = {thisRef(s, e->loc)}; if (!isSub(b->k[0]->ty->cls, y->fn->cls)) { err(e->loc, "'%s' is not static and needs an object", y->name->c_str()); throw CompileError{}; } b->flag2 = true; } return b; }
      return symRef(y, e->loc, s); }
    case EK::Member: return bindMember(e, s);
    case EK::Super: { BX* t = thisRef(s, e->loc); if (!t->ty->cls->base) { err(e->loc, "class '%s' has no base class", t->ty->cls->name->c_str()); throw CompileError{}; } BX* b = mk(BO::This, t->ty->cls->base->ty, e->loc); b->flag2 = true; return b; }
    case EK::Index: { if (e->a[0]->k == EK::Ident || e->a[0]->k == EK::Member || e->a[0]->k == EK::Index) return bindIndex(e, s); [[fallthrough]]; }
    default: return bind(e, s);
  }
}
BX* Elab::plain(BX* b, Scope* s, Expr* e) {   // 함수 이름만 쓴 경우 인자 없는 호출로 바꾼다
  (void)e; if (b->op == BO::Func) return callFunc(b->fn, b->k.empty() ? nullptr : b->k[0], nullptr, s, b->flag2, b->loc); return b;
}
BX* Elab::bindName(Expr* e, Scope* s) { return plain(nameRef(e, s), s, e); }
BX* Elab::bindMember(Expr* e, Scope* s) {
  BX* b = nameRef(e->a[0], s); if (b->op == BO::Func) { fnDecls(b->fn); if (!b->fn->automatic_ && b->fn->body) if (Symbol* y = findIn(b->fn->body, e->name)) return symRef(y, e->loc, b->fn->body); b = plain(b, s, e->a[0]); }
  return memberOf(b, e->name, e, s);
}
void Elab::checkAccess(bool loc, bool prot, ClassType* own, const string& n, Scope* s, SrcLoc l) {   // local과 protected (8.18)
  if ((!loc && !prot) || !own) return; for (Scope* c = s; c; c = c->lex) if (c->k == Scope::Class && (c->cls == own || c->cls->sym == own->sym || (!loc && isSub(c->cls, own)))) return;
  err(l, "'%s' is %s in class '%s'", n.c_str(), loc ? "local" : "protected", own->name->c_str());
}
BX* Elab::memberOf(BX* b, Atom n, Expr* e, Scope* s) {
  SrcLoc l = e->loc; Type* t = b->ty;
  if (b->op == BO::Sig && b->aux && *n == "index") { Signal* ix = (Signal*)b->aux; BX* r = mk(BO::Sig, (Type*)ix->ty, l); r->sig = ix; return r; }
  if (b->op == BO::ScopeR) {
    if (b->flag) { for (Scope* t : tops) if (t->name == n) { BX* r = mk(BO::ScopeR, tyVoid, l); r->sc = t; return r; } err(l, "'%s' not found in $root", n->c_str()); throw CompileError{}; }
    if (!b->sc) { err(l, "instance array '%s' needs an index", b->sym->name->c_str()); throw CompileError{}; }
    Symbol* y = findIn(b->sc, n); if (y && y->sc && y->sc != b->sc && y->sc->k == Scope::Package && b->sc->k != Scope::Package && b->sc->k != Scope::Unit) { err(l, "'%s' is imported into '%s' and cannot be accessed by a hierarchical name", n->c_str(), hierName(b->sc).c_str()); throw CompileError{}; }
    if (!y) { err(l, "'%s' not found in '%s'", n->c_str(), hierName(b->sc).c_str()); throw CompileError{}; }
    if (y->k == Symbol::Modport) { BX* r = mk(BO::ScopeR, tyVoid, l); r->sc = b->sc; r->name = n; return r; }
    if (b->name) {   // modport를 거친 접근
      auto mi = b->sc->syms.find(b->name); if (mi != b->sc->syms.end() && mi->second->k == Symbol::Modport) { bool ok = false; for (auto& p : mi->second->item->mports) if (p.name == n) { ok = true; if (p.e) return bind(p.e, b->sc); if (y->k == Symbol::Var || y->k == Symbol::Net) { BX* r = symRef(y, l, b->sc); if (p.dir == Dir::In) r->flag2 = true; return r; } } if (!ok && (y->k == Symbol::Var || y->k == Symbol::Net)) { err(l, "'%s' is not listed in modport '%s'", n->c_str(), b->name->c_str()); } } }
    if (y->k == Symbol::Local) { err(l, "automatic variable '%s' cannot be accessed by a hierarchical name", n->c_str()); throw CompileError{}; }
    if (y->k == Symbol::ScopeArr || y->k == Symbol::ScopeS) return symRef(y, l, b->sc);
    if (y->k == Symbol::TypeS || y->k == Symbol::ClassS || (y->k == Symbol::Param && y->vd && y->vd->isTypeParam)) if (b->sc->k == Scope::Module || b->sc->k == Scope::GenBlk || b->sc->k == Scope::Program) { err(l, "type '%s' cannot be referenced by a hierarchical name", n->c_str()); throw CompileError{}; }
    if (constOnly && y->k == Symbol::Param && b->sc->modScope()->k == Scope::Module) { Scope* m = s->modScope(); for (Scope* q = b->sc->modScope(); q && q != m; q = q->parent) if (q->parent && q->parent->modScope() == m && m->k == Scope::Module) { err(l, "parameter '%s' of a lower instance cannot be used in a constant expression", n->c_str()); throw CompileError{}; } }
    return symRef(y, l, b->sc);
  }
  if (b->op == BO::Clk) {
    if (*n == "triggered") return seqMethod(b->sym, n, s, l); Symbol* v = findIn(b->sym->scope, n); if (!v || v->k != Symbol::ClockVar) { err(l, "'%s' is not a member of clocking block '%s'", n->c_str(), b->sym->name->c_str()); throw CompileError{}; } return bindClkVar(v, b->k.empty() ? nullptr : b->k[0], l); }
  if (b->op == BO::ModR) { if (b->sym->k == Symbol::Sequence || b->sym->k == Symbol::Property) return seqMethod(b->sym, n, s, l); if (b->sym->k == Symbol::Specparam) { return b; } err(l, "'%s' has no member '%s'", b->sym->name->c_str(), n->c_str()); throw CompileError{}; }
  if (b->op == BO::TypeR) {
    if (t->k == Type::Class) { Symbol* y = findMember(t->cls, n); if (y) return symRef(y, l, s); }
    if (t->k == Type::Enum) { for (auto& m : t->en) if (m.name == n) return mkConst(m.v, t, l); }
    err(l, "'%s' is not a member of the type", n->c_str()); throw CompileError{}; }
  switch (t->k) {
    case Type::Struct: case Type::PStruct:
      for (size_t i = 0; i < t->f.size(); i++) if (t->f[i].name == n) {
        Field& f = t->f[i]; if (t->k == Type::PStruct) { if (f.ty->k == Type::Void) { err(l, "void member '%s' has no value", n->c_str()); throw CompileError{}; } if (t->tagged && t->w > (u32)t->l) { BX* r = mk(BO::Sel, f.ty, l, {b}); r->sw = f.ty->w; r->n2 = (i64)i + 1; r->flag2 = b->flag2; return fold(r); } return partSel(b, t->isUnion ? 0 : f.off, f.ty->w, l, f.ty); }   // n2: 태그 검사
        if (f.ty->k == Type::Void) { err(l, "void member '%s' has no value", n->c_str()); throw CompileError{}; }
        BX* r = mk(BO::Field, f.ty, l, {b}); r->n = i; return fold(r); }
      if (t->k == Type::Struct) { err(l, "struct has no member '%s'", n->c_str()); throw CompileError{}; } break;
    case Type::Class: {
      Symbol* y = findMember(t->cls, n);
      if (!y) { if (*n == "randomize" || randBuiltin(n)) return bindMethod(b, n, nullptr, s); err(l, "class '%s' has no member '%s'", t->cls->specName.c_str(), n->c_str()); throw CompileError{}; }
      checkAccess(y->isLocalAcc, y->isProt, y->k == Symbol::Func ? y->fn->cls : y->cls, *n, s, l);
      if (y->k == Symbol::Prop) { resolve(y); if (y->sig) return symRef(y, l, s); BX* r = mk(BO::Prop, y->ty, l, {b}); r->n = y->idx; r->sym = y; return r; }
      if (y->k == Symbol::Func) { BX* r = mk(BO::Func, tyVoid, l); r->fn = y->fn; r->sym = y; if (!y->fn->isStatic) r->k = {b}; r->flag2 = b->flag2 && b->op == BO::This; return r; }
      if (y->k == Symbol::CoverG) { err(l, "covergroup type '%s' is not a value", n->c_str()); throw CompileError{}; }
      if (y->k == Symbol::Specparam && y->item) { BX* r = mk(BO::ModR, tyVoid, l, {b}); r->sym = y; return r; }
      return symRef(y, l, s); }
    case Type::VIf: {
      Scope* p = ifProto(t); Symbol* y = findIn(p, n); if (!y) { err(l, "interface '%s' has no member '%s'", t->ifc->name->c_str(), n->c_str()); throw CompileError{}; }
      if (y->k == Symbol::Modport) { Type* q = new Type(*t); q->modport = n; BX* r = conv(b, q, l); return r; }
      if (y->k == Symbol::Var || y->k == Symbol::Net) { resolve(y); BX* r = mk(BO::VifSig, y->ty, l, {b}); r->sym = y; r->name = n; return r; }
      if (y->k == Symbol::ScopeS) { Type* q = new Type; q->k = Type::VIf; q->w = 0; q->ifc = y->scope->mod; q->ifScope = y->scope; BX* r = mk(BO::VifSig, q, l, {b}); r->sym = y; r->name = n; return r; }
      if (y->k == Symbol::Func) { BX* r = mk(BO::Func, tyVoid, l, {b}); r->fn = y->fn; r->sym = y; r->flag = true; return r; }
      if (y->k == Symbol::Clocking) { BX* r = mk(BO::Clk, tyEvent, l, {b}); r->sym = y; return r; }
      return symRef(y, l, p); }
    default: break;
  }
  return bindMethod(b, n, nullptr, s);
}

// ---------------------------------------------------------------- 선택
BX* Elab::partSel(BX* b, i64 lsb, u32 w, SrcLoc l, Type* rt) {
  if (!rt) rt = tyBits(w, false, b->ty->four);
  if (b->op == BO::Sel && b->k.size() == 1 && !b->n2 && lsb >= 0 && lsb + w <= b->sw && b->n >= 0) { BX* r = mk(BO::Sel, rt, l, {b->k[0]}); r->n = b->n + lsb; r->sw = w; r->flag2 = b->flag2; return fold(r); }
  BX* r = mk(BO::Sel, rt, l, {b}); r->n = lsb; r->sw = w; r->flag2 = b->flag2; return fold(r);
}
BX* Elab::dynSel(BX* b, BX* off, u32 w, SrcLoc l, Type* rt) { if (!rt) rt = tyBits(w, false, b->ty->four); BX* r = mk(BO::Sel, rt, l, {b, off}); r->n = 0; r->n2 = 1; r->sw = w; r->flag2 = b->flag2; return fold(r); }
static bool vecLike(const Type* t) { return t->k == Type::PArray || t->k == Type::PStruct || t->atom || (t->k == Type::Enum && (t->w > 1 || (t->el && (t->el->k == Type::PArray || t->el->atom)))); }
BX* Elab::assocKey(BX* i, Type* k, SrcLoc l) {   // 색인의 x, z는 2-state로 바꾸기 전에 봐야 한다 (7.8.6)
  BX* c = assignConv(i, k, l, "associative array index"); return k->bits() && !k->four && i->ty->bits() && i->ty->four ? conv(i, tyBits(k->w, k->sg, true), l) : c;
}
BX* Elab::sel(BX* b, BX* idx, SrcLoc l) {
  Type* t = b->ty;
  if (t->k == Type::Assoc) { if (t->key) idx = assocKey(idx, t->key, l); else if (!idx->ty->bits()) { err(l, "wildcard associative array needs an integral index"); throw CompileError{}; } BX* r = mk(BO::Elem, t->el, l, {b, idx}); r->flag2 = b->flag2; return r; }
  if (idx->ty->isReal()) { err(l, "index must not be real"); throw CompileError{}; }
  if (!idx->ty->bits()) { err(l, "index must be an integral value"); throw CompileError{}; }
  if (t->k == Type::Str) return fold(mk(BO::StrIdx, tyByte, l, {b, idx}));
  if (t->array()) {
    if (t->k == Type::Fixed && idx->isConst && !idx->cv.hasX()) { i64 p = t->pos(idx->cv.toI64(idx->ty->sg)); if (p < 0 || p >= (i64)t->count()) warnAt(l, "array index %s is out of range [%ld:%ld]", wv::dec(idx->cv.words(), idx->cv.w, idx->ty->sg).c_str(), (long)t->l, (long)t->r); }
    BX* r = mk(BO::Elem, t->el, l, {b, idx}); r->flag2 = b->flag2; return fold(r); }
  if (!t->bits()) { err(l, "cannot index a value of type %s", tyName(t).c_str()); throw CompileError{}; }
  if (!vecLike(t)) { err(l, "cannot select a bit of a scalar"); throw CompileError{}; }
  if (t->k == Type::Enum && t->el && t->el->k == Type::PArray) t = t->el;   // enum은 바탕 타입의 범위를 따른다
  u32 ew = t->k == Type::PArray ? t->el->w : 1; Type* et = t->k == Type::PArray ? t->el : t->four ? tyLogic : tyBit; i64 lo = t->k == Type::PArray ? t->r : 0; bool desc = t->k != Type::PArray || t->l >= t->r;
  if (idx->isConst) {
    bool far = false; if (idx->cv.w > 64) { const u64* q = idx->cv.words(); u64 e = idx->ty->sg && q[nW(idx->cv.w) - 1] >> ((idx->cv.w - 1) % 64) & 1 ? ~0ull : 0; for (u32 i = 1; i < nW(idx->cv.w); i++) if (q[i] != (i + 1 == nW(idx->cv.w) ? e & topMask(idx->cv.w) : e)) far = true; }   // 64비트로 자르면 안 되는 색인
    if (idx->cv.hasX() || far) { BX* r = mk(BO::Sel, et, l, {b}); r->n = -(i64)ew; r->sw = ew; return fold(r); }
    i64 i = idx->cv.toI64(idx->ty->sg), o = (desc ? i - lo : lo - i) * ew; if (o < 0 || o >= (i64)t->w) warnAt(l, "bit select [%ld] is out of range", (long)i); return partSel(b, o, ew, l, et); }
  BX* r = mk(BO::Sel, et, l, {b, idx}); r->n = desc ? -lo * ew : lo * ew; r->n2 = desc ? ew : -(i64)ew; r->sw = ew; r->flag2 = b->flag2; return r;
}
BX* Elab::bindIndex(Expr* e, Scope* s) {
  BX* b = nameRef(e->a[0], s); SrcLoc l = e->loc;
  if (b->op == BO::TypeR) { if (e->k == EK::PlusSel || e->k == EK::MinusSel) { err(l, "an indexed part select is not a valid type dimension"); throw CompileError{}; } if (!b->ty->bits()) { err(l, "packed dimensions cannot be added to %s", tyName(b->ty).c_str()); throw CompileError{}; } Dim d; d.k = e->k == EK::Index ? Dim::Size : Dim::Range; d.l = e->a[1]; d.r = e->k == EK::PartSel ? e->a[2] : nullptr; return mk(BO::TypeR, applyDim(b->ty, d, s, b->ty->bits() && d.k == Dim::Range), l); }
  if (b->op == BO::ScopeR) {
    if (b->sc || !b->sym || b->sym->k != Symbol::ScopeArr) { err(l, "'%s' is not an array", b->sym ? b->sym->name->c_str() : "scope"); throw CompileError{}; }
    Symbol* y = b->sym; i64 i = constInt(e->a[1], s); Scope* r = nullptr;
    if (e->k != EK::Index) { if (e->k == EK::PartSel) { i64 j = constInt(e->a[2], s); Symbol* n = new Symbol(*y); n->arr.clear(); n->al = i; n->ar = j; for (i64 k = i;; k += i <= j ? 1 : -1) { i64 q = y->al <= y->ar ? k - y->al : y->al - k; if (q < 0 || q >= (i64)y->arr.size()) { err(l, "instance array index out of range"); throw CompileError{}; } n->arr.push_back(y->arr[q]); if (k == j) break; } BX* x = mk(BO::ScopeR, tyVoid, l); x->sym = n; return x; } err(l, "unsupported select on an instance array"); throw CompileError{}; }
    if (y->isRef) { auto& ix = *(vector<i64>*)y->aux; for (size_t k = 0; k < ix.size(); k++) if (ix[k] == i) r = y->arr[k]; }
    else if (y->aux) { Type* t = (Type*)y->aux; i64 k = t->pos(i); u32 in = t->el->count(); if (k >= 0 && k < (i64)t->count()) { Symbol* n = new Symbol(*y); n->aux = nullptr; n->arr.assign(y->arr.begin() + k * in, y->arr.begin() + (k + 1) * in); n->al = t->el->l; n->ar = t->el->r; BX* x = mk(BO::ScopeR, tyVoid, l); x->sym = n; return x; } }
    else { i64 k = y->al <= y->ar ? i - y->al : y->al - i; if (k >= 0 && k < (i64)y->arr.size()) r = y->arr[k]; }
    if (!r) { err(l, "index %ld is out of range for '%s'", (long)i, y->name->c_str()); throw CompileError{}; }
    BX* x = mk(BO::ScopeR, tyVoid, l); x->sc = r; x->sym = y; x->name = y->viaModport; return x; }
  if (b->op == BO::Func) b = plain(b, s, e->a[0]);
  Type* t = b->ty; dollar.push_back(b); struct Pop { vector<BX*>& d; ~Pop() { d.pop_back(); } } pop{dollar};
  if (e->k == EK::Index) return sel(b, bind(e->a[1], s), l);
  if (e->k == EK::PartSel) {
    if (t->k == Type::Queue || t->k == Type::Dyn) { BX* lo = bind(e->a[1], s); BX* hi = bind(e->a[2], s); BX* r = mk(BO::Slice, t->k == Type::Queue ? t : tyArr(Type::Queue, t->el), l, {b, lo, hi}); return r; }
    BX* x = bindC(e->a[1], s); BX* y = bindC(e->a[2], s);
    if (!x->isConst || !y->isConst) { err(l, "part select bounds must be constant"); throw CompileError{}; }
    if (!x->ty->bits() || !y->ty->bits()) { err(l, "part select bounds must be integers"); throw CompileError{}; }
    if (x->cv.hasX() || y->cv.hasX()) { if (!t->bits() || !vecLike(t)) { err(l, "part select bounds contain x or z"); throw CompileError{}; } warnAt(l, "part select bounds contain x or z"); return partSel(b, t->w, t->w, l); }   // 읽으면 x, 쓰면 효과 없음 (11.5.1)
    i64 a = x->cv.toI64(x->ty->sg), c = y->cv.toI64(y->ty->sg);
    if (t->k == Type::Fixed) { i64 p = t->pos(a), q = t->pos(c); if (p > q) { err(l, "array slice direction does not match the declaration"); throw CompileError{}; } BX* r = mk(BO::Slice, tyArr(Type::Fixed, t->el, a, c), l, {b}); r->n = p; r->n2 = 0; r->sw = (u32)(q - p + 1); if (p < 0 || q >= (i64)t->count()) err(l, "array slice is out of range"); return fold(r); }
    if (!t->bits() || !vecLike(t)) { err(l, "cannot take a part select of %s", t->bits() ? "a scalar" : tyName(t).c_str()); throw CompileError{}; }
    if (t->k == Type::Enum && t->el && t->el->k == Type::PArray) t = t->el;
    bool pa = t->k == Type::PArray; i64 L = pa ? t->l : (i64)t->w - 1, R = pa ? t->r : 0; u32 ew = pa ? t->el->w : 1; bool desc = L >= R;
    if (desc ? a < c : a > c) { err(l, "part select [%ld:%ld] is reversed", (long)a, (long)c); throw CompileError{}; }
    u64 n = (a > c ? a - c : c - a) + 1; i64 o = (desc ? c - R : R - c) * ew; if (n * ew > (1u << 24)) { err(l, "part select is too wide"); throw CompileError{}; }
    if (o < 0 || o + (i64)(n * ew) > (i64)t->w) warnAt(l, "part select [%ld:%ld] is out of range", (long)a, (long)c);
    return partSel(b, o, (u32)n * ew, l, pa && t->el->w > 1 ? tyPA(t->el, a, c, false) : nullptr); }
  // +: / -:
  BX* i = bind(e->a[1], s); BX* wb = bindC(e->a[2], s); if (!wb->isConst || !wb->ty->bits() || wb->cv.hasX()) { err(l, "indexed part select width must be a constant"); throw CompileError{}; }
  i64 w = wb->cv.toI64(wb->ty->sg); if (w <= 0) { err(l, "indexed part select width must be positive"); throw CompileError{}; } if (!i->ty->bits()) { err(l, "index must be an integral value"); throw CompileError{}; }
  bool plus = e->k == EK::PlusSel;
  if (t->k == Type::Fixed || t->k == Type::Dyn || t->k == Type::Queue) {
    bool asc = t->k != Type::Fixed || t->l <= t->r; i64 L = t->k == Type::Fixed ? t->l : 0; BX* r = mk(BO::Slice, tyArr(Type::Fixed, t->el, 0, w - 1), l, {b, i});
    if (asc) { r->n = -L - (plus ? 0 : w - 1); r->n2 = 1; } else { r->n = L - (plus ? w - 1 : 0); r->n2 = -1; } r->sw = (u32)w; if (t->k == Type::Fixed && w > (i64)t->count()) err(l, "array slice is larger than the array"); return fold(r); }
  if (!t->bits() || !vecLike(t)) { err(l, "cannot take a part select of %s", t->bits() ? "a scalar" : tyName(t).c_str()); throw CompileError{}; }
  if (t->k == Type::Enum && t->el && t->el->k == Type::PArray) t = t->el;
  bool pa = t->k == Type::PArray; i64 R = pa ? t->r : 0; u32 ew = pa ? t->el->w : 1; bool desc = !pa || t->l >= t->r; Type* rt = ew > 1 ? tyPA(t->el, w - 1, 0, false) : nullptr;
  i64 add = desc ? (plus ? -R : -R - w + 1) * ew : (plus ? R - w + 1 : R) * ew, mul = desc ? ew : -(i64)ew;
  if (i->isConst) { if (i->cv.hasX()) return partSel(b, -(w * ew), (u32)w * ew, l, rt); return partSel(b, i->cv.toI64(i->ty->sg) * mul + add, (u32)w * ew, l, rt); }
  BX* r = mk(BO::Sel, rt ? rt : tyBits((u32)w, false, t->four), l, {b, i}); r->n = add; r->n2 = mul; r->sw = (u32)w * ew; r->flag2 = b->flag2; return r;
}

// ---------------------------------------------------------------- 변환
BX* Elab::conv(BX* b, Type* t, SrcLoc l, bool isCast) {
  if (b->ty == t && b->op != BO::Unbased && !(isCast && t->bits() && (b->op == BO::Bin || b->op == BO::Un || b->op == BO::Cond))) return b;   // 캐스트 안쪽은 바깥 폭과 부호의 영향을 받지 않는다
  if (b->op == BO::Unbased && t->bits()) { u32 w = t->w; Value v = b->n == 0 ? Value::mkInt(w, 0) : b->n == 2 ? (t->four ? Value::mkZ(w) : Value::mkInt(w, 0)) : b->n == 3 ? (t->four ? Value::mkX(w) : Value::mkInt(w, 0)) : Value::mkInt(w, 0); if (b->n == 1) { u64* q = v.words(); for (u32 i = 0; i < nW(w); i++) q[i] = ~0ull; q[nW(w) - 1] &= topMask(w); } if (isCast) { Value o = Value::mkInt(w, b->cv.a, t->four ? b->cv.b : 0); v = o; } return mkConst(v, t, l); }
  if (b->op == BO::Null && t->handle()) return mkConst(Value::mkObj(nullptr), t, l);
  if (t->k == Type::Str && b->op == BO::Const && b->name) { BX* r = mkConst(Value::mkStr(*b->name), tyString, l); r->name = b->name; return r; }
  if (t->isReal() && b->ty->isReal() && t->k == Type::Real) return b->ty == t ? b : fold(mk(BO::Conv, t, l, {b}));
  BX* r = mk(BO::Conv, t, l, {b}); r->flag = isCast; if (t->k == Type::VIf && b->op == BO::ScopeR) { return mkConst(Value::mkObj(b->sc), t, l); } r->unsized = b->unsized && t->bits() && t->w == b->ty->w;
  return fold(r);
}
BX* Elab::assignConv(BX* b, Type* t, SrcLoc l, const char* what) {
  Type* f = b->ty; auto bad = [&](const char* why = "") -> BX* { err(l, "%s: cannot convert %s to %s%s", what, b->op == BO::TypeR ? "a type" : b->op == BO::ScopeR ? "a scope" : tyName(f).c_str(), tyName(t).c_str(), why); throw CompileError{}; };
  if (b->op == BO::TypeR || b->op == BO::ModR || (b->op == BO::ScopeR && t->k != Type::VIf)) return bad();
  if (t->k == Type::Untyped) return b; if (b->op == BO::Stream && !b->flag && t->bits() && b->ty->w > t->w) { err(l, "%s: the stream has %u bits but the target has only %u", what, b->ty->w, t->w); throw CompileError{}; }
  if (f == t && b->op != BO::Unbased) return b;
  if (b->op == BO::Null) { if (!t->handle()) return bad(); return conv(b, t, l); }
  if (f->k == Type::Void && b->op != BO::ScopeR) return bad(" (void value)");
  if (t->bits()) {
    if (f->isReal()) return t->k == Type::Enum ? bad(" without a cast") : conv(b, t, l);
    if (f->k == Type::Str) { if (b->op == BO::Const && b->name) return conv(strConst(this, *b->name, l), t, l); return bad(); }
    if (!f->bits()) { if (b->op == BO::Stream) return conv(b, t, l); return bad(); }
    if (t->k == Type::Enum && !(b->op == BO::Conv && b->ty == t)) return bad(" without a cast");
    return conv(b, t, l); }
  if (t->isReal()) { if (f->bits() || f->isReal()) return conv(b, t, l); return bad(); }
  switch (t->k) {
    case Type::Str: if (f->bits() && (isStrLit(b) || b->op == BO::Concat || (b->isConst && f->w % 8 == 0 && b->sym))) return conv(b, t, l); return f->k == Type::Str ? b : bad();
    case Type::Class: if (f->k == Type::Class && isSub(f->cls, t->cls)) return conv(b, t, l); return bad();
    case Type::VIf: if (b->op == BO::ScopeR && b->sc && b->sc->mod == t->ifc) return conv(b, t, l); if (f->k == Type::VIf && f->ifc == t->ifc) return conv(b, t, l); return bad();
    case Type::Event: case Type::Chandle: if (b->op == BO::Clk) return b; if (f->k == t->k) return b; return bad();
    case Type::Fixed: case Type::Dyn: case Type::Queue:
      if (b->op == BO::Stream) return conv(b, t, l);
      if (t->k == Type::Fixed && t->el->bits() && !t->el->four && t->el->w == 8 && b->isConst && f->bits() && isStrLit(b)) {   // 5.9: 문자열을 byte 배열에 왼쪽부터 채운다
        BX* a = mk(BO::Agg, t, l); u32 n = f->w / 8, m = t->count(); for (u32 i = 0; i < m; i++) { Value v = Value::mkInt(8, 0); if (i < n) wv::extract(v.words(), 8, b->cv.words(), f->w, (n - 1 - i) * 8); a->k.push_back(mkConst(v, t->el, l)); } return fold(a); }
      if (f->k != Type::Fixed && f->k != Type::Dyn && f->k != Type::Queue) return bad();
      if (t->k == Type::Fixed && f->k == Type::Fixed && t->count() != f->count()) return bad(" (array sizes differ)");
      if (!tyEquiv(t->el, f->el)) { { if (!(t->el->k == Type::Class && f->el->k == Type::Class && isSub(f->el->cls, t->el->cls))) return bad(); } }
      if (t->k == f->k && t->k != Type::Queue) return tyEquiv(t, f) ? b : conv(b, t, l); return conv(b, t, l);
    case Type::Assoc: if (tyEquiv(t, f)) return b; return bad();
    case Type::Struct: if (b->op == BO::Stream) return conv(b, t, l); if (f->k == Type::Struct && f->name && f->name == t->name && f->f.size() == t->f.size()) return b; return bad();
    case Type::CoverG: if (f->k == Type::CoverG) return b; return bad();
    default: return bad();
  }
}
bool Elab::isLv(BX* b) {
  switch (b->op) {
    case BO::Sig: return !(b->sym && b->sym->k == Symbol::Param); case BO::Local: case BO::Prop: case BO::VifSig: return true; case BO::Clk: return b->sym->k == Symbol::ClockVar;
    case BO::Elem: case BO::Field: case BO::StrIdx: case BO::Sel: case BO::Slice: return isLv(b->k[0]);
    case BO::Concat: case BO::Agg: case BO::Stream: for (BX* k : b->k) if (!isLv(k)) return false; return true;
    default: return false;
  }
}

// ---------------------------------------------------------------- 연산자
static bool isCmp(T t) { return t == T::EqEq || t == T::NotEq || t == T::CaseEq || t == T::CaseNe || t == T::WildEq || t == T::WildNe || t == T::Lt || t == T::Le || t == T::Gt || t == T::Ge; }
static bool isLog(T t) { return t == T::AndAnd || t == T::OrOr || t == T::Arrow || t == T::Equiv || t == T::AndAndAnd; }
BX* Elab::toBool(BX* b) {
  if (b->ty->bits() || b->ty->isReal() || b->ty->handle()) return b; if (b->op == BO::TypeR || b->op == BO::ScopeR || b->op == BO::ModR || !b->ty->handle()) { err(b->loc, "%s cannot be used as a condition", b->ty->k == Type::Void ? "a void value" : tyName(b->ty).c_str()); throw CompileError{}; } return b;
}
BX* Elab::binop(T op, BX* l, BX* r, SrcLoc loc) {
  auto bad = [&]() -> BX* { err(loc, "operator '%s' cannot be applied to %s and %s", tokName(op), tyName(l->ty).c_str(), tyName(r->ty).c_str()); throw CompileError{}; };
  auto mkb = [&](Type* t) { BX* b = mk(BO::Bin, t, loc, {l, r}); b->t = op; return fold(b); };
  for (BX* x : {l, r}) if (x->op == BO::ModR || (x->op == BO::ScopeR && !isCmp(op)) || (x->ty->k == Type::Void && x->op != BO::ScopeR) ) { err(x->loc, "operand of '%s' has no value", tokName(op)); throw CompileError{}; }
  if (l->op == BO::TypeR && r->op == BO::TypeR && isCmp(op)) { bool eq = tyMatch(l->ty, r->ty); return mkConst(Value::mkInt(1, (op == T::EqEq || op == T::CaseEq) ? eq : !eq), tyBit, loc); }
  if (l->op == BO::TypeR || r->op == BO::TypeR) { err(loc, "operand of '%s' is a type", tokName(op)); throw CompileError{}; }
  if (isLog(op)) { toBool(l); toBool(r); bool four = (l->ty->four && l->ty->bits()) || (r->ty->four && r->ty->bits()); return mkb(four ? tyLogic : tyBit); }
  Type *a = l->ty, *b = r->ty;
  if (a->handle() || b->handle() || l->op == BO::ScopeR || r->op == BO::ScopeR) {
    if (op != T::EqEq && op != T::NotEq && op != T::CaseEq && op != T::CaseNe) return bad();
    if (l->op == BO::ScopeR) { if (b->k != Type::VIf) return bad(); l = conv(l, b, loc); } else if (r->op == BO::ScopeR) { if (a->k != Type::VIf) return bad(); r = conv(r, a, loc); }
    a = l->ty; b = r->ty; if (!a->handle() || !b->handle()) return bad(); if ((a->k == Type::VIf || b->k == Type::VIf) && op != T::EqEq && op != T::NotEq) return bad();   // 25.9: ==와 !=만 있다
    if (a->k == Type::Class && b->k == Type::Class && !isSub(a->cls, b->cls) && !isSub(b->cls, a->cls)) return bad();
    if (a->k != b->k && a->k != Type::Null && b->k != Type::Null) return bad(); return mkb(tyBit); }
  if (a->k == Type::Str || b->k == Type::Str) {
    if (!isCmp(op) || op == T::WildEq || op == T::WildNe) return bad(); if (a->k != Type::Str) { if (!a->bits()) return bad(); l = conv(l, tyString, loc); } if (b->k != Type::Str) { if (!b->bits()) return bad(); r = conv(r, tyString, loc); } return mkb(tyBit); }
  if (a->aggr() || b->aggr()) {
    if (op != T::EqEq && op != T::NotEq && op != T::CaseEq && op != T::CaseNe) return bad(); if (!(tyEquiv(a, b) || (a->array() && b->array() && a->el->bits() && b->el->bits() && a->el->w == b->el->w))) return bad(); return mkb(tyLogic); }
  if (a->isReal() || b->isReal()) {
    if (!(a->isReal() || a->bits()) || !(b->isReal() || b->bits())) return bad();
    switch (op) { case T::Plus: case T::Minus: case T::Star: case T::Slash: case T::StarStar: l = conv(l, tyReal, loc); r = conv(r, tyReal, loc); return mkb(tyReal); case T::EqEq: case T::NotEq: case T::Lt: case T::Le: case T::Gt: case T::Ge: case T::CaseEq: case T::CaseNe: l = conv(l, tyReal, loc); r = conv(r, tyReal, loc); return mkb(tyBit); default: return bad(); } }
  if (!a->bits() || !b->bits()) return bad();
  if (isCmp(op)) return mkb((a->four || b->four) && op != T::CaseEq && op != T::CaseNe ? tyLogic : tyBit);
  if (op == T::Shl || op == T::Shr || op == T::AShl || op == T::AShr || op == T::StarStar) { BX* x = mkb(tyBits(a->w, a->sg, a->four || b->four || op == T::StarStar)); x->unsized = l->unsized && r->unsized; return x; }
  BX* x = mkb(tyBits(std::max(a->w, b->w), a->sg && b->sg, a->four || b->four || op == T::Slash || op == T::Percent)); x->unsized = l->unsized && r->unsized; return x;
}
BX* Elab::bindBin(Expr* e, Scope* s, Type* want) {
  (void)want; Expr *x = e->a[0], *y = e->a[1]; BX *l, *r;
  if (x->k == EK::Pattern && !x->ty && y->k != EK::Pattern) { r = bind(y, s); l = bind(x, s, r->ty); } else { l = bind(x, s); r = bind(y, s, l->ty->k == Type::Void ? nullptr : l->ty); }
  if (l->op == BO::Stream || r->op == BO::Stream) { err(e->loc, "a streaming concatenation must be cast before it is used as an operand"); throw CompileError{}; }
  if (isCmp(e->op) && l->ty->aggr() && r->op == BO::Concat && y->k == EK::Concat) r = bind(y, s, l->ty);
  return binop(e->op, l, r, e->loc);
}
BX* Elab::bindUn(Expr* e, Scope* s) {
  BX* a = bind(e->a[0], s); Type* t = a->ty; T op = e->op; SrcLoc l = e->loc;
  auto mku = [&](Type* rt) { BX* b = mk(BO::Un, rt, l, {a}); b->t = op; b->unsized = a->unsized && (op == T::Minus || op == T::Plus || op == T::Tilde); return fold(b); };
  if (a->op == BO::TypeR || a->op == BO::ScopeR || a->op == BO::ModR) { err(l, "operand of '%s' has no value", tokName(op)); throw CompileError{}; } if (a->op == BO::Stream) { err(l, "a streaming concatenation must be cast before it is used as an operand"); throw CompileError{}; }
  if (op == T::Not) { toBool(a); return mku(t->bits() && t->four ? tyLogic : tyBit); }
  if (t->isReal()) { if (op == T::Plus) return a; if (op == T::Minus) return mku(tyReal); }
  if (!t->bits()) { err(l, "operator '%s' cannot be applied to %s", tokName(op), tyName(t).c_str()); throw CompileError{}; }
  switch (op) { case T::Plus: case T::Minus: case T::Tilde: return mku(tyBits(t->w, t->sg, t->four)); default: return mku(t->four ? tyLogic : tyBit); }
}
BX* Elab::asgOp(BX* l, T op, BX* r, SrcLoc loc) {   // l op= r 의 새 값. 좌변이 단순하면 다시 읽고, 아니면 LhsVal로 읽는다
  static const std::map<T, T> m = {{T::PlusEq, T::Plus}, {T::MinusEq, T::Minus}, {T::StarEq, T::Star}, {T::SlashEq, T::Slash}, {T::PercentEq, T::Percent}, {T::AndEq, T::And}, {T::OrEq, T::Or}, {T::XorEq, T::Xor}, {T::ShlEq, T::Shl}, {T::ShrEq, T::Shr}, {T::AShlEq, T::AShl}, {T::AShrEq, T::AShr}, {T::PlusPlus, T::Plus}, {T::MinusMinus, T::Minus}};
  BX* cur = l; if (!pure(l)) { cur = mk(BO::LhsVal, l->ty, loc); } BX* v = binop(m.at(op), cur, r, loc); if (l->ty->k == Type::Enum && (op == T::PlusPlus || op == T::MinusMinus)) return conv(v, l->ty, loc, true); return assignConv(v, l->ty, loc);
}

// ---------------------------------------------------------------- 묶음
static bool arrLike(const Type* t) { return t && (t->k == Type::Fixed || t->k == Type::Dyn || t->k == Type::Queue); }
BX* Elab::bindCast(Expr* e, Scope* s) {
  SrcLoc l = e->loc;
  if (e->op == T::kw_signed || e->op == T::kw_unsigned || e->op == T::kw_const) { BX* b = bind(e->a[0], s); if (e->op == T::kw_const) return b; if (!b->ty->bits()) { err(l, "signing cast needs an integral operand"); throw CompileError{}; } return conv(b, tyBits(b->ty->w, e->op == T::kw_signed, b->ty->four), l, true); }
  Type* t = nullptr;
  if (e->ty) t = type(e->ty, s, true); else {
    Expr* c = e->a[1]; if (c->k == EK::Ident || c->k == EK::Scope || c->k == EK::Index || c->k == EK::PartSel || c->k == EK::Member) { BX* x = bindC(c, s); if (x->op == BO::TypeR) { if (c->k == EK::Index || c->k == EK::PartSel) { err(l, "a cast type cannot have dimensions"); throw CompileError{}; } t = x->ty; } }
    if (!t) { i64 n = constInt(c, s); if (n <= 0) { err(l, "cast size must be positive"); throw CompileError{}; } if (n > 1 << 24) { err(l, "cast size is too large"); throw CompileError{}; } BX* b = bind(e->a[0], s); if (b->ty->k == Type::Str && b->op == BO::Const) b = strConst(this, *b->name, l); if (!b->ty->bits()) { err(l, "size cast needs an integral operand"); throw CompileError{}; } if (b->op == BO::Unbased) return conv(b, tyBits((u32)n, false, true), l); return conv(b, tyBits((u32)n, b->ty->sg, b->ty->four), l, true); } }
  BX* b = bind(e->a[0], s, t);
  if (t->k == Type::Void) { if (b->ty->k == Type::Void) { err(l, "a void cast needs a function that returns a value"); throw CompileError{}; } return b; }
  if (b->ty == t) return b; if (b->op == BO::Stream && !b->flag && t->bits() && t->w != b->ty->w) { err(l, "cannot cast a stream of %u bits to a type of %u bits", b->ty->w, t->w); throw CompileError{}; }
  Type* f = b->ty; auto packable = [](const Type* q) { std::function<bool(const Type*)> g = [&](const Type* x) -> bool { if (x->bits() || x->k == Type::Str) return true; if (x->array()) return g(x->el); if (x->k == Type::Struct) { for (auto& m : x->f) if (!g(m.ty)) return false; return true; } return false; }; return g(q); };
  if (b->op == BO::Null && t->handle()) return conv(b, t, l);
  if (t->bits() || t->isReal() || t->k == Type::Str) { if (f->bits() || f->isReal() || f->k == Type::Str || b->op == BO::Stream || (packable(f) && !t->isReal())) { if (t->k == Type::Str && f->isReal()) { err(l, "cannot cast real to string"); throw CompileError{}; } if (t->isReal() && f->k == Type::Str) { err(l, "cannot cast string to real"); throw CompileError{}; } return conv(b, t, l, true); } }
  else if (t->aggr()) { if (tyEquiv(t, f)) return b; if (arrLike(t) && arrLike(f) && tyEquiv(t->el, f->el)) return conv(b, t, l); if (packable(t) && (packable(f) || b->op == BO::Stream)) return conv(b, t, l, true); }
  else if (t->k == Type::Class && f->k == Type::Class && (isSub(f->cls, t->cls))) return conv(b, t, l); else if (t->k == Type::VIf) return assignConv(b, t, l);
  else if (t->k == f->k && t->k != Type::Class) return b;
  err(l, "cannot cast %s to %s", tyName(f).c_str(), tyName(t).c_str()); throw CompileError{};
}
BX* Elab::bindStream(Expr* e, Scope* s) {
  BX* b = mk(BO::Stream, tyVoid, e->loc); b->t = e->op; b->n = 1;
  if (e->ty) { Type* t = type(e->ty, s); if (!t->bits()) { err(e->loc, "stream slice size must be a packed type"); throw CompileError{}; } b->n = t->w; }
  else if (e->with) { BX* x = nullptr; if (e->with->k == EK::Ident || e->with->k == EK::Scope) { x = bindC(e->with, s); if (x->op == BO::TypeR) b->n = x->ty->w; else x = nullptr; } if (!x) { b->n = constInt(e->with, s); if (b->n <= 0) { err(e->loc, "stream slice size must be positive"); throw CompileError{}; } } }
  u64 w = 0; bool dyn = false, four = false; std::function<u64(const Type*)> bw = [&](const Type* t) -> u64 { if (t->bits()) { four |= t->four; return t->w; } if (t->k == Type::Fixed) return bw(t->el) * t->count(); if (t->k == Type::Struct) { u64 n = 0; for (auto& f : t->f) n += bw(f.ty); return n; } if (t->k == Type::Dyn || t->k == Type::Queue || t->k == Type::Str) { dyn = true; if (t->el) bw(t->el); return 0; } err(e->loc, "type %s cannot be streamed", tyName(t).c_str()); throw CompileError{}; };
  for (Expr* x : e->a) { BX* k; if (x->k == EK::Index || true) { k = bind(x, s); } if (k->op == BO::Unbased || (k->op == BO::Const && k->unsized)) { err(x->loc, "unsized value in a stream"); throw CompileError{}; } w += k->op == BO::Stream && k->flag ? (dyn = true, 0) : bw(k->ty); b->k.push_back(k); }
  if (dyn) { b->flag = true; b->ty = tyArr(Type::Queue, four ? tyLogic : tyBit); } else { if (!w) { err(e->loc, "empty stream"); throw CompileError{}; } b->ty = tyBits((u32)w, false, four); }
  return fold(b);
}
BX* Elab::bindPattern(Expr* e, Scope* s, Type* want) {
  if (e->ty) want = type(e->ty, s); SrcLoc l = e->loc;
  if (!want || want->k == Type::Void) { err(l, "assignment pattern needs a type from its context"); throw CompileError{}; }
  Type* t = want; vector<std::pair<Expr*, Expr*>> kv; vector<Expr*> pos;
  if (e->op == T::Star) { i64 n = constInt(e->a[0], s); if (n < 0 || n > 1 << 24) { err(l, "invalid replication count"); throw CompileError{}; } for (i64 i = 0; i < n; i++) for (size_t j = 1; j < e->a.size(); j++) pos.push_back(e->a[j]); }
  else for (size_t i = 0; i + 1 < e->a.size() || i + 1 == e->a.size(); i += 2) { if (i + 1 >= e->a.size()) break; if (e->a[i]) kv.push_back({e->a[i], e->a[i + 1]}); else pos.push_back(e->a[i + 1]); }
  if (!kv.empty() && !pos.empty()) { err(l, "assignment pattern mixes keyed and positional items"); throw CompileError{}; }
  auto item = [&](Expr* x, Type* et, bool dflt) -> BX* {   // default는 원소가 집합체면 안쪽까지 적용된다
    if (dflt && (et->k == Type::Fixed || et->k == Type::Struct || ((et->k == Type::PStruct || (et->k == Type::PArray && et->el->w > 1))))) {
      BX* b = nullptr; if (x->k == EK::Pattern) b = bind(x, s, et); else { bool q = quietBind; quietBind = true; try { b = assignConv(bind(x, s, et), et, x->loc); } catch (CompileError&) { b = nullptr; } quietBind = q; if (b && et->bits()) { BX* raw = bind(x, s, et); if (raw->ty != et) b = nullptr; } }
      if (b) return b; Expr* p = new Expr; p->k = EK::Pattern; p->loc = x->loc; Expr* d = new Expr; d->k = EK::Default; d->loc = x->loc; p->a = {d, x}; return bind(p, s, et); }
    return assignConv(bind(x, s, et), et, x->loc, "assignment pattern"); };
  if (t->k == Type::Struct || t->k == Type::PStruct) {
    if (t->isUnion) { err(l, "assignment pattern cannot be used for a union"); throw CompileError{}; }
    vector<BX*> v(t->f.size(), nullptr);
    if (kv.empty()) { if (pos.size() != t->f.size()) { err(l, "assignment pattern has %zu items but the struct has %zu members", pos.size(), t->f.size()); throw CompileError{}; } for (size_t i = 0; i < v.size(); i++) v[i] = item(pos[i], t->f[i].ty, false); }
    else {
      Expr* def = nullptr; vector<std::pair<Type*, Expr*>> tk; for (auto& [k, x] : kv) { if (k->k == EK::Default) { if (def) err(k->loc, "duplicate default in assignment pattern"); def = x; continue; } bool ok = false; if (k->k == EK::Ident && !k->params) for (size_t i = 0; i < v.size(); i++) if (t->f[i].name == k->name) { if (v[i]) err(k->loc, "member '%s' is set twice", k->name->c_str()); v[i] = item(x, t->f[i].ty, false); ok = true; } if (ok) continue; Type* q = typeOfExprName(k, s, true); if (!q) { err(k->loc, "struct has no member '%s'", k->name ? k->name->c_str() : "?"); throw CompileError{}; } tk.push_back({q, x}); }
      for (size_t i = 0; i < v.size(); i++) if (!v[i]) { for (auto it = tk.rbegin(); it != tk.rend() && !v[i]; ++it) if (tyEquiv(it->first, t->f[i].ty)) v[i] = item(it->second, t->f[i].ty, false); if (!v[i] && def) v[i] = item(def, t->f[i].ty, true); if (!v[i]) { err(l, "member '%s' has no value in the assignment pattern", t->f[i].name->c_str()); throw CompileError{}; } } }
    if (t->k == Type::PStruct) { BX* c = mk(BO::Concat, t, l, v); return fold(c); }
    return fold(mk(BO::Agg, t, l, v)); }
  if (t->k == Type::PArray || t->k == Type::Fixed || t->k == Type::Enum || t->k == Type::Int) {
    if (t->k == Type::Int && !t->atom && t->w == 1) { err(l, "an assignment pattern cannot be used for a scalar"); throw CompileError{}; }
    Type* q = t; if (t->k == Type::Enum || t->k == Type::Int) q = tyBits(t->w, t->sg, t->four); u32 n = q->count(); vector<BX*> v(n, nullptr);
    if (kv.empty()) { if (pos.size() != n) { err(l, "assignment pattern has %zu items but the array has %u elements", pos.size(), n); throw CompileError{}; } BX* prev = nullptr; for (u32 i = 0; i < n; i++) v[i] = i && pos[i] == pos[i - 1] ? prev : (prev = item(pos[i], q->el, false)); }
    else { Expr* def = nullptr; vector<std::pair<Type*, Expr*>> tk; for (auto& [k, x] : kv) { if (k->k == EK::Default) { if (def) err(k->loc, "duplicate default in assignment pattern"); def = x; continue; } if (k->k == EK::Real) { err(k->loc, "an array pattern index must be an integer"); throw CompileError{}; } if (Type* z = typeOfExprName(k, s, true)) { tk.push_back({z, x}); continue; } i64 i = constInt(k, s), p = q->l <= q->r ? i - q->l : q->l - i; if (p < 0 || p >= n) { err(k->loc, "array index %ld is out of range", (long)i); throw CompileError{}; } if (v[p]) err(k->loc, "index %ld is set twice", (long)i); v[p] = item(x, q->el, false); }
      BX* dv = nullptr; for (u32 i = 0; i < n; i++) if (!v[i]) { if (!dv) { for (auto it = tk.rbegin(); it != tk.rend() && !dv; ++it) if (tyEquiv(it->first, q->el)) dv = item(it->second, q->el, false); if (!dv && def) dv = item(def, q->el, true); if (!dv) { err(l, "assignment pattern does not set every element"); throw CompileError{}; } } v[i] = dv; } }
    if (t->k != Type::Fixed) return fold(mk(BO::Concat, t, l, v)); return fold(mk(BO::Agg, t, l, v)); }
  if (t->k == Type::Dyn || t->k == Type::Queue) {
    if (t->maxSize >= 0 && (i64)pos.size() > t->maxSize && !diag.noWarn && !quietBind)  fprintf(stderr, "%s: Warning: Array pattern assignment has more elements (%zu) than bounded queue '%s' supports (%lld).\n         Only using first %lld elements.\n", locStr(l).c_str(), pos.size(), asgName ? asgName->c_str() : "?", (long long)t->maxSize, (long long)t->maxSize); // 넘치는 원소도 계산은 한다
    vector<BX*> v; if (kv.empty()) { for (Expr* x : pos) v.push_back(item(x, t->el, false)); } else { std::map<i64, BX*> m; Expr* def = nullptr; for (auto& [k, x] : kv) { if (k->k == EK::Default) { err(k->loc, "a default item needs an array of fixed size"); throw CompileError{}; } i64 i = constInt(k, s); if (i < 0 || i > 1 << 24) { err(k->loc, "invalid index"); throw CompileError{}; } m[i] = item(x, t->el, false); } i64 n = m.empty() ? 0 : m.rbegin()->first + 1; for (i64 i = 0; i < n; i++) { auto it = m.find(i); if (it != m.end()) v.push_back(it->second); else if (def) v.push_back(item(def, t->el, true)); else { err(l, "assignment pattern does not set every element"); throw CompileError{}; } } }
    return fold(mk(BO::Agg, t, l, v)); }
  if (t->k == Type::Assoc) {
    BX* b = mk(BO::Agg, t, l); if (!pos.empty()) { err(l, "associative array pattern needs keys"); throw CompileError{}; } b->flag2 = false;
    for (auto& [k, x] : kv) { if (k->k == EK::Default) { b->aux = item(x, t->el, false); b->flag2 = true; continue; } BX* kb = bind(k, s); if (t->key) kb = assignConv(kb, t->key, k->loc); b->k.push_back(kb); b->k.push_back(item(x, t->el, false)); } if (b->aux && !((BX*)b->aux)->isConst) return b; return fold(b); }
  err(l, "assignment pattern cannot be used for %s", tyName(t).c_str()); throw CompileError{};
}
BX* Elab::bindNew(Expr* e, Scope* s, Type* want) {
  SrcLoc l = e->loc;
  if (e->op == T::LBrack) { if (!want || want->k != Type::Dyn) { err(l, "new[] needs a dynamic array target"); throw CompileError{}; } BX* n = bind(e->a[0], s); if (!n->ty->bits()) { err(l, "array size must be integral"); throw CompileError{}; } BX* b = mk(BO::NewArr, want, l, {n}); if (e->with) b->k.push_back(assignConv(bind(e->with, s, want), want, l)); return b; }
  if (e->op == T::kw_new) { BX* o = bind(e->a[0], s); if (o->ty->k != Type::Class) { err(l, "shallow copy needs a class object"); throw CompileError{}; } return mk(BO::NewCopy, o->ty, l, {o}); }
  if (want && want->k == Type::CoverG) return newCover(want, e, s);
  if (!want || want->k != Type::Class) { err(l, "'new' needs a class handle target"); throw CompileError{}; }
  ClassType* c = want->cls; if (c->layout == 0) layout(c); if (c->isVirtual) { err(l, "cannot create an object of virtual class '%s'", c->name->c_str()); throw CompileError{}; }
  BX* b = mk(BO::New, want, l); b->flag2 = true; Expr* call = new Expr; call->k = EK::Call; call->loc = l; call->a.push_back(nullptr); call->a.insert(call->a.end(), e->a.begin(), e->a.end()); call->argNames = e->argNames;
  if (c->ctor) checkAccess(c->ctor->decl->isLocal, c->ctor->decl->isProt, c->ctor->cls, "new", s, l);
  if (c->ctor) { BX* k = callFunc(c->ctor, nullptr, call, s, true, l); b->k = k->k; b->fn = c->ctor; } else if (!e->a.empty()) { err(l, "constructor of '%s' takes no arguments", c->name->c_str()); }
  return b;
}
BX* Elab::expandLet(Symbol* y, Expr* call, Scope* s) {
  Item* it = y->item; Scope* sc = mkScope(Scope::Block, y->name, nullptr, y->sc, it->loc); sc->mod = y->sc->mod; vector<bool> done(it->ports.size(), false);
  auto set = [&](size_t i, BX* v) { VarDecl* p = it->ports[i]; if (p->type && (p->type->k != TypeSpec::Implicit || !p->type->packed.empty()) && p->type->kw != T::kw_untyped) v = assignConv(v, typeDims(type(p->type, y->sc), p->dims, y->sc, false), v->loc); Symbol* a = new Symbol; a->k = Symbol::Var; a->name = p->name; a->state = 2; a->alias = v; a->sc = sc; a->ty = v->ty; sc->syms[p->name] = a; done[i] = true; };
  size_t n = call ? call->a.size() - 1 : 0; if (n > it->ports.size()) { err(call->loc, "too many arguments for '%s'", y->name->c_str()); throw CompileError{}; }
  for (size_t i = 0; i < n; i++) { size_t k = i; if (i < call->argNames.size() && call->argNames[i]) { k = it->ports.size(); for (size_t j = 0; j < it->ports.size(); j++) if (it->ports[j]->name == call->argNames[i]) k = j; if (k == it->ports.size()) { err(call->loc, "'%s' has no argument '%s'", y->name->c_str(), call->argNames[i]->c_str()); throw CompileError{}; } } if (call->a[i + 1]) set(k, bind(call->a[i + 1], s)); }
  for (size_t i = 0; i < it->ports.size(); i++) if (!done[i]) { if (!it->ports[i]->init) { err(call ? call->loc : y->loc, "argument '%s' of '%s' has no value", it->ports[i]->name->c_str(), y->name->c_str()); throw CompileError{}; } set(i, bind(it->ports[i]->init, y->sc)); }
  static int depth = 0; if (++depth > 100) { depth = 0; err(it->loc, "recursive let"); throw CompileError{}; } sc->automatic_ = true; BX* r = bind(it->target, sc); depth--; r->paren = true; return r;
}

BX* Elab::bind(Expr* e, Scope* s, Type* want) {
  SrcLoc l = e->loc;
  switch (e->k) {
    case EK::Number: return bindNumber(e, true);
    case EK::Real: return mkConst(Value::mkReal(strtod(e->name->c_str(), nullptr)), tyReal, l);
    case EK::Time: { const string& u = *e->aux; if (u == "step") return mkConst(Value::mkReal(std::pow(10.0, minPrec == 100 ? s->precExp - s->unitExp : minPrec - s->unitExp)), tyReal, l); int x = u == "s" ? 0 : u == "ms" ? -3 : u == "us" ? -6 : u == "ns" ? -9 : u == "ps" ? -12 : -15; int d = x - s->unitExp; double v = strtod(e->name->c_str(), nullptr); v = d >= 0 ? v * std::pow(10.0, d) : v / std::pow(10.0, -d); double q = std::pow(10.0, s->unitExp - s->precExp); v = std::round(v * q) / q; return mkConst(Value::mkReal(v), tyReal, l); }
    case EK::String: return strConst(this, *e->name, l);
    case EK::Ident: case EK::Member: return plain(nameRef(e, s), s, e);
    case EK::Scope: { if (*e->name == "new") { Expr* c = new Expr; c->k = EK::Call; c->loc = l; c->a = {e}; return bindCall(c, s, want); } return plain(nameRef(e, s), s, e); }
    case EK::Super: err(l, "'super' cannot be used alone"); throw CompileError{};
    case EK::Index: case EK::PartSel: case EK::PlusSel: case EK::MinusSel: return bindIndex(e, s);
    case EK::Unary: return bindUn(e, s);
    case EK::Binary: if (hasMatch(e)) { Scope* sc; return matchExpr(e, s, sc); } return bindBin(e, s, want);
    case EK::MinTypMax: return bind(e->a[opt.mtm], s, want);
    case EK::Cond: {
      Scope* ts = s; BX* c = hasMatch(e->a[0]) ? matchExpr(e->a[0], s, ts) : toBool(bind(e->a[0], s)); BX *a = bind(e->a[1], ts, want), *b = bind(e->a[2], s, want); Type *x = a->ty, *y = b->ty; Type* t;
      if (e->a[1]->k == EK::Pattern && !want && e->a[2]->k != EK::Pattern) a = bind(e->a[1], ts, y);
      if (a->op == BO::TypeR || b->op == BO::TypeR || a->op == BO::ModR || b->op == BO::ModR) { err(l, "operand of ?: has no value"); throw CompileError{}; }
      if (x == y) t = x; else if (x->isReal() || y->isReal()) { t = tyReal; a = assignConv(a, t, l); b = assignConv(b, t, l); }
      else if (x->k == Type::Str || y->k == Type::Str) { t = tyString; if (!isStrLit(a) || !isStrLit(b)) { if (!(x->bits() || x->k == Type::Str) || !(y->bits() || y->k == Type::Str)) { err(l, "operands of ?: have incompatible types"); throw CompileError{}; } } a = conv(a, t, l); b = conv(b, t, l); }
      else if (x->bits() && y->bits()) t = tyBits(std::max(x->w, y->w), x->sg && y->sg, x->four || y->four);
      else if (x->handle() && y->handle()) { if (x->k == Type::Null) t = y; else if (y->k == Type::Null) t = x; else if (x->k == Type::Class && y->k == Type::Class) { t = isSub(x->cls, y->cls) ? y : isSub(y->cls, x->cls) ? x : nullptr; if (!t) { for (ClassType* q = x->cls; q && !t; q = q->base) if (isSub(y->cls, q)) t = q->ty; } if (!t) { err(l, "operands of ?: have unrelated class types"); throw CompileError{}; } } else t = x; if (t->k != Type::Null) { a = conv(a, t, l); b = conv(b, t, l); } }
      else if (tyEquiv(x, y)) t = x; else if (arrLike(x) && arrLike(y) && tyEquiv(x->el, y->el)) { t = want && arrLike(want) ? want : x->k == Type::Fixed && y->k != Type::Fixed ? y : x; a = assignConv(a, t, l); b = assignConv(b, t, l); }
      else if (x->k == Type::VIf || y->k == Type::VIf) { t = x->k == Type::VIf ? x : y; a = assignConv(a, t, l); b = assignConv(b, t, l); }
      else { err(l, "operands of ?: have incompatible types %s and %s", tyName(x).c_str(), tyName(y).c_str()); throw CompileError{}; }
      BX* r = mk(BO::Cond, t, l, {c, a, b}); r->unsized = a->unsized && b->unsized;
      if (c->isConst && c->ty->bits() && !c->cv.hasX()) { BX* k = c->cv.isTrue() ? a : b; if (k->isConst && !(a->isConst && b->isConst)) { r->cv = evalConst(conv(k, t, l)); r->isConst = true; return r; } }
      return fold(r); }
    case EK::Concat: {
      if (want && arrLike(want)) {   // 언팩 배열 연결
        BX* b = mk(BO::Agg, want, l); b->flag = true; for (Expr* x : e->a) { BX* k; if (x->k == EK::Concat && want->el->bits()) { k = bind(x, s, want->el); } else k = bind(x, s, want->el->aggr() ? nullptr : want->el); if (arrLike(k->ty) && !(tyEquiv(k->ty, want->el)) ) { if (!(tyEquiv(k->ty->el, want->el) || (k->ty->el->bits() && want->el->bits() && k->ty->el->w == want->el->w))) { err(x->loc, "array element types differ in concatenation"); throw CompileError{}; } b->k.push_back(k); } else b->k.push_back(assignConv(k, want->el, x->loc)); }
        if (want->k == Type::Fixed) { u64 n = 0; bool dyn = false; for (BX* k : b->k) { if (k->ty == want->el || !arrLike(k->ty) || tyEquiv(k->ty, want->el)) n++; else if (k->ty->k == Type::Fixed) n += k->ty->count(); else dyn = true; } if (!dyn && n != want->count()) { err(l, "concatenation has %lu elements but the array has %u", (unsigned long)n, want->count()); throw CompileError{}; } }
        return fold(b); }
      vector<BX*> v; bool str = false; size_t drop = 0; for (Expr* x : e->a) { zeroOk = x->k == EK::Repl; BX* k = bind(x, s); zeroOk = false; if (k->op == BO::Concat && k->k.empty() && k->flag) continue; if (k->op == BO::Repl && k->flag && !k->n) { v.push_back(k); drop++; continue; } if (k->ty->k == Type::Str) str = true; v.push_back(k); }
      if (drop && (str || drop == v.size())) { std::erase_if(v, [](BX* k) { return k->op == BO::Repl && k->flag && !k->n; }); drop = 0; }
      if (v.empty()) { if (e->a.empty()) { err(l, want ? "empty concatenation" : "empty concatenation is not allowed here"); } else err(l, "concatenation has zero width"); throw CompileError{}; }
      if (str) { for (BX*& k : v) { if (k->ty->k != Type::Str) { if (!k->ty->bits()) { err(k->loc, "cannot concatenate %s with a string", tyName(k->ty).c_str()); throw CompileError{}; } k = conv(k, tyString, k->loc); } } return fold(mk(BO::StrCat, tyString, l, v)); }
      u64 w = 0; bool four = false; for (BX* k : v) { if (drop && k->op == BO::Repl && k->flag && !k->n) continue; if (k->ty->k == Type::Void || !k->ty->bits()) { err(k->loc, "%s cannot be used in a concatenation", k->ty->k == Type::Void ? "this expression" : tyName(k->ty).c_str()); throw CompileError{}; } if (k->unsized && (k->op == BO::Unbased || k->isConst) && k->op != BO::Repl) { if (k->op == BO::Unbased || !k->sym) { err(k->loc, "unsized constant in concatenation"); throw CompileError{}; } } w += k->ty->w; four |= k->ty->four; }
      if (w > 1u << 24) { err(l, "concatenation is too wide"); throw CompileError{}; }
      BX* r = mk(BO::Concat, tyBits((u32)w, false, four), l, v); r->flag2 = drop > 0; return fold(r); }
    case EK::Repl: {
      bool zero = zeroOk || (want && want->k == Type::Str); zeroOk = false; Expr* in = new Expr; in->k = EK::Concat; in->loc = l; in->a.assign(e->a.begin() + 1, e->a.end()); BX* c = bindC(e->a[0], s); BX* x = bind(in, s);
      if (x->ty->k == Type::Str) { if (!c->ty->bits()) { err(l, "replication count must be integral"); throw CompileError{}; } BX* r = mk(BO::Repl, tyString, l, {x, c}); return fold(r); }
      if (!c->isConst) { if (want && want->k == Type::Str) return mk(BO::Repl, tyString, l, {conv(x, tyString, l), c}); err(l, "replication count must be a constant"); throw CompileError{}; }
      if (!c->ty->bits() || c->cv.hasX()) { err(l, "replication count must be a known integer"); throw CompileError{}; } i64 n = c->cv.toI64(c->ty->sg); if (n < 0) { err(l, "replication count must not be negative"); throw CompileError{}; }
      if (n == 0 && !zero) { err(l, "replication count may be zero only inside a concatenation"); throw CompileError{}; }
      if (n == 0 && !pure(x)) { BX* z = mk(BO::Repl, tyLogic, l, {x}); z->flag = true; z->n = 0; return z; }   // 값은 없지만 함수는 한 번 실행한다 (11.4.12.1)
      if (n == 0) { BX* z = mk(BO::Concat, tyLogic, l); z->flag = true; z->isConst = true; z->cv = Value::mkInt(1, 0); return z; }   // 0번 복제: 바깥 연결에서 사라진다
      if ((u64)n * x->ty->w > 1u << 24) { err(l, "replication is too wide"); throw CompileError{}; }
      BX* r = mk(BO::Repl, tyBits((u32)(n * x->ty->w), false, x->ty->four), l, {x}); r->n = n; return fold(r); }
    case EK::Stream: return bindStream(e, s);
    case EK::Pattern: return bindPattern(e, s, want);
    case EK::Call: return bindCall(e, s, want);
    case EK::SysCall: return bindSys(e, s);
    case EK::Cast: return bindCast(e, s);
    case EK::TypeRef: return mk(BO::TypeR, type(e->ty, s, true), l);
    case EK::New: return bindNew(e, s, want);
    case EK::Inside: {
      BX* x = bind(e->a[0], s); BX* b = mk(BO::Inside, tyLogic, l, {x});   // k: x, 이후 (lo, hi|null) 쌍
      for (size_t i = 1; i < e->a.size(); i++) { Expr* r = e->a[i]; if (r->k == EK::Range) { BX* lo = r->a[0]->k == EK::Dollar ? nullptr : bind(r->a[0], s); BX* hi = r->a[1]->k == EK::Dollar ? nullptr : bind(r->a[1], s); BX* c = nullptr; if (lo) c = binop(T::Ge, x, lo, l); if (hi) { BX* d = binop(T::Le, x, hi, l); c = c ? binop(T::AndAnd, c, d, l) : d; } if (!c) c = mkConst(Value::mkInt(1, 1), tyBit, l); b->k.push_back(c); } else { BX* v = bind(r, s, x->ty); if (v->ty->array() && !x->ty->array()) { BX* q = mk(BO::Inside, tyLogic, l, {x, v}); q->flag = true; b->k.push_back(q); } else b->k.push_back(binop(x->ty->bits() && v->ty->bits() ? T::WildEq : T::EqEq, x, v, l)); } }
      return fold(b); }
    case EK::Dollar: {
      if (dollar.empty()) { BX* b = mk(BO::Dollar, tyInt, l); return b; } BX* q = dollar.back(); if (q->ty->k == Type::Queue) { BX* n = mk(BO::Method, tyInt, l, {q}); n->name = intern("size"); return binop(T::Minus, n, mkConst(Value::mkInt(32, 1), tyInt, l), l); } err(l, "'$' is only allowed for queues here"); throw CompileError{}; }
    case EK::Null: return mk(BO::Null, tyNull, l);
    case EK::This: return thisRef(s, l);
    case EK::IncDec: {
      BX* v = bind(e->a[0], s); if (!isLv(v)) { err(l, "operand of '%s' is not a variable", tokName(e->op)); throw CompileError{}; } if (!v->ty->bits() && !v->ty->isReal()) { err(l, "'%s' needs an integral or real variable", tokName(e->op)); throw CompileError{}; }
      BX* nv = asgOp(v, e->op, mkConst(Value::mkInt(32, 1), tyInt, l), l); BX* b = mk(BO::IncDec, v->ty, l, {v, nv}); b->flag = e->post; b->t = e->op; return b; }
    case EK::AssignE: { BX* v = bind(e->a[0], s); if (!isLv(v)) { err(l, "left side of assignment is not a variable"); throw CompileError{}; } BX* r = bind(e->a[1], s, v->ty); r = e->op == T::Assign ? assignConv(r, v->ty, l) : asgOp(v, e->op, r, l); BX* b = mk(BO::AssignE, v->ty, l, {v, r}); return b; }
    case EK::Tagged: return bindTagged(e, s, want);
    case EK::Matches: { Scope* sc; return matchExpr(e, s, sc); }
    case EK::Default: case EK::Star: case EK::Empty: case EK::Range: case EK::EdgeE: case EK::Clocked: case EK::Dist: err(l, "this construct is not allowed in an expression"); throw CompileError{};
  }
  err(l, "unsupported expression"); throw CompileError{};
}

// ---------------------------------------------------------------- 함수 호출
BX* Elab::callFunc(FuncInfo* f, BX* self, Expr* call, Scope* s, bool isSuper, SrcLoc l, size_t first) {
  sig(f); need(f); BX* b = mk(BO::Call, f->ret ? f->ret : tyVoid, l); b->fn = f; b->flag = self != nullptr; b->flag2 = isSuper; if (self) b->k.push_back(self);
  vector<Expr*> given(f->args.size(), nullptr); size_t n = call ? call->a.size() - first : 0;
  if (n == 1 && !call->a[first] && f->args.empty()) n = 0;
  if (n > f->args.size()) { err(l, "too many arguments for '%s' (%zu given, %zu expected)", f->name->c_str(), n, f->args.size()); throw CompileError{}; }
  for (size_t i = 0; i < n; i++) { size_t k = i; Atom an = i < call->argNames.size() ? call->argNames[i] : nullptr; if (an) { k = given.size(); for (size_t j = 0; j < given.size(); j++) if (f->args[j].name == an) k = j; if (k == given.size()) { err(l, "'%s' has no argument '%s'", f->name->c_str(), an->c_str()); throw CompileError{}; } if (given[k]) err(l, "argument '%s' is given twice", an->c_str()); } given[k] = call->a[first + i]; }
  for (size_t i = 0; i < given.size(); i++) {
    ArgInfo& a = f->args[i]; Expr* x = given[i]; Scope* xs = s; if (!x) { x = a.init; xs = f->scope; if (a.sym && a.sym->sc) xs = a.sym->sc->lex; if (!x) { err(l, "argument '%s' of '%s' is missing", a.name->c_str(), f->name->c_str()); throw CompileError{}; } }
    BX* v = bind(x, xs, a.ty); if (a.dir == Dir::Ref || a.dir == Dir::ConstRef) { BX* q = v; while (q->op == BO::Elem || q->op == BO::Field) q = q->k[0]; bool net = q->op == BO::Sig && q->sym && q->sym->k == Symbol::Net; if (net || q->op == BO::Sel || !isLv(v)) { err(x->loc, "argument '%s' is passed by reference and needs a variable%s", a.name->c_str(), net ? ", not a net" : q->op == BO::Sel ? ", not a part of a vector" : ""); throw CompileError{}; } }
    if (a.dir == Dir::In || a.dir == Dir::None) { b->k.push_back(a.ty->k == Type::Untyped && v->ty->k != Type::Untyped ? mk(BO::Conv, a.ty, x->loc, {v->isConst && v->isLit && isStrLit(v) ? conv(v, tyString, x->loc) : v}) : assignConv(v, a.ty, x->loc, "argument")); continue; }
    if (!isLv(v) || (v->sym && v->op == BO::Sig && v->sym->isConst && a.dir != Dir::ConstRef)) { if (a.dir == Dir::ConstRef) { v = assignConv(v, a.ty, x->loc, "argument"); b->k.push_back(v); continue; } err(x->loc, "argument '%s' of '%s' must be a variable", a.name->c_str(), f->name->c_str()); throw CompileError{}; }
    if (a.dir == Dir::Ref || a.dir == Dir::ConstRef) { if (a.ty->k != Type::Untyped && !tyEquiv(v->ty, a.ty) && !(v->ty->bits() && a.ty->bits() && v->ty->w == a.ty->w)) { if (!(arrLike(v->ty) && arrLike(a.ty) && tyEquiv(v->ty->el, a.ty->el)) && !(v->ty->k == Type::Class && a.ty->k == Type::Class && isSub(v->ty->cls, a.ty->cls))) { if (a.dir == Dir::ConstRef) { b->k.push_back(assignConv(v, a.ty, x->loc, "argument")); continue; } err(x->loc, "ref argument '%s' needs type %s but got %s", a.name->c_str(), tyName(a.ty).c_str(), tyName(v->ty).c_str()); throw CompileError{}; } } }
    else { bool strict = v->ty->k == Type::Enum && a.ty != v->ty; if (!strict) { BX* dummy = mk(BO::LhsVal, a.ty, x->loc); if (a.ty != v->ty) assignConv(dummy, v->ty, x->loc, "output argument"); } }
    b->k.push_back(v); }
  if (constOnly && !f->isTask) { bool c = true; for (BX* k : b->k) if (!k->isConst) c = false; if (c && !self) { bool ro = true; for (auto& a : f->args) if (a.dir != Dir::In && a.dir != Dir::None) ro = false; if (ro) { compileFn(f); if (f->hier) { err(l, "function '%s' calls a function by a hierarchical name (%s) and cannot be a constant function", f->name->c_str(), locStr(f->hier->loc).c_str()); throw CompileError{}; } if (f->code) { std::function<void(Scope*)> ini = [&](Scope* q) { for (Symbol* y : q->order) if (y->k == Symbol::Var && y->sig && y->vd && y->vd->init) { BX* i = assignConv(bindC(y->vd->init, q, y->ty), y->ty, y->loc); if (i->isConst) y->sig->v = i->cv; } for (Scope* c : q->kids) ini(c); }; if (f->body) ini(f->body); Value v; lower(b)->evv(nullptr, v); b->cv = std::move(v); b->isConst = true; std::function<void(Scope*)> rst = [&](Scope* q) { for (Symbol* y : q->order) if (y->k == Symbol::Var && y->sig && y->ty) y->sig->v = defVal(y->ty); for (Scope* c : q->kids) rst(c); }; if (f->body) rst(f->body); } } } }
  return b;
}
BX* Elab::bindCall(Expr* e, Scope* s, Type* want) {
  Expr* c = e->a[0]; SrcLoc l = e->loc; static const Atom aRand = intern("randomize"), aNew = intern("new");
  if (c->k == EK::Ident) {
    if (c->name == aRand && !find(s, aRand)) { return bindRandomize(nullptr, e, s); }
    if (randBuiltin(c->name) && !find(s, c->name)) for (Scope* q = s; q; q = q->lex) if (q->k == Scope::Class) return bindMethod(thisRef(s, l), c->name, e, s);   // 클래스 안에서 이름만 쓴 rand_mode() 등은 this의 것 (18.8)
    Symbol* y = find(s, c->name, true); if (!y) { err(l, "function or task '%s' is not declared", c->name->c_str()); throw CompileError{}; }
    if (y->k == Symbol::Let) return expandLet(y, e, s);
    if (y->k != Symbol::Func) { for (Scope* q = s; q; q = q->lex) if (q->k == Scope::Func && q->fn && q->fn->retSym == y) { BX* self = nullptr; if (q->fn->cls && !q->fn->isStatic) self = thisRef(s, l); return callFunc(q->fn, self, e, s, false, l); } if (y->k == Symbol::Sequence || y->k == Symbol::Property) { BX* b = mk(BO::ModR, tyVoid, l); b->sym = y; b->ast = e; return b; } err(l, "'%s' is not a function or task", c->name->c_str()); throw CompileError{}; }
    BX* f = symRef(y, l, s); return callFunc(f->fn, f->k.empty() ? nullptr : f->k[0], e, s, false, l); }
  if (c->k == EK::Scope) {
    if (c->name == aRand && c->a[0]->k == EK::Ident && *c->a[0]->name == "std") { return bindRandomize(nullptr, e, s); }
    if (c->name == aNew) { Type* t = typeOfExprName(c->a[0], s, false); if (!t) throw CompileError{}; Expr* n = new Expr; n->k = EK::New; n->op = T::LParen; n->loc = l; n->a.assign(e->a.begin() + 1, e->a.end()); n->argNames = e->argNames; if (want && want->k == Type::Class && t->k == Type::Class && !isSub(t->cls, want->cls)) { err(l, "'%s' is not derived from '%s'", tyName(t).c_str(), tyName(want).c_str()); throw CompileError{}; } return bindNew(n, s, t); }
    Symbol* y = scopedLookup(c, s, false); if (!y) throw CompileError{}; if (y->k == Symbol::Let) return expandLet(y, e, s); }
  if (c->k == EK::Member && c->name == aNew) {   // super.new(...)
    if (c->a[0]->k != EK::Super) { err(l, "'new' cannot be called on an object"); throw CompileError{}; }
    BX* t = thisRef(s, l); ClassType* base = t->ty->cls->base; if (!base) { err(l, "class has no base class"); throw CompileError{}; } if (!base->ctor) { BX* b = mk(BO::Null, tyVoid, l); return b; } return callFunc(base->ctor, t, e, s, true, l); }
  if (c->k == EK::Member) {
    BX* o = nameRef(c->a[0], s); if (o->op == BO::Func) o = plain(o, s, c->a[0]);
    if (o->op == BO::Sig && o->aux && *c->name == "index") {   // 7.12.4: item.index(차원)
      if (e->a.size() > 2) { err(l, "index(): wrong number of arguments"); throw CompileError{}; } if (e->a.size() == 2 && e->a[1]) { BX* d = bind(e->a[1], s); if (!d->isConst || d->cv.k != VK::Int || d->cv.toI64(true) != 1) { err(l, "index(): only dimension 1 is supported"); throw CompileError{}; } } return memberOf(o, c->name, c, s); }
    if (o->ty->k == Type::Class && o->op != BO::TypeR && !findMember(o->ty->cls, c->name)) return bindMethod(o, c->name, e, s);
    if (o->op != BO::ScopeR && o->op != BO::Clk && o->op != BO::ModR && o->op != BO::TypeR && o->ty->k != Type::Class && o->ty->k != Type::VIf) { if (!(o->ty->k == Type::Struct) || *c->name == "rand_mode") return bindMethod(o, c->name, e, s); }
    if (o->op == BO::ScopeR && !o->sc && !o->flag) return bindMethod(o, c->name, e, s);
    if (o->op == BO::ModR && o->sym->k == Symbol::Specparam) return bindMethod(o, c->name, e, s);
    if (o->op == BO::ScopeR && o->sc && o->sc->k != Scope::Package) for (Scope* q = s; q; q = q->lex) if (q->k == Scope::Func && q->fn) { if (!q->fn->hier) q->fn->hier = e; break; }
    BX* f = memberOf(o, c->name, c, s); if (f->op != BO::Func) { if (f->op == BO::Method || f->op == BO::Sys) return f; err(l, "'%s' is not a function or task", c->name->c_str()); throw CompileError{}; }
    BX* r = callFunc(f->fn, f->k.empty() ? nullptr : f->k[0], e, s, f->flag2, l); if (f->flag) r->aux = f->sym; return r; }
  BX* f = nameRef(c, s); if (f->op != BO::Func) { err(l, "expression is not a function or task"); throw CompileError{}; }
  BX* r = callFunc(f->fn, f->k.empty() ? nullptr : f->k[0], e, s, f->flag2, l); if (f->flag) r->aux = f->sym; return r;
}
