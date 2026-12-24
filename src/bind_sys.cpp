// 시스템 함수, 내장 메서드의 이름과 타입 결정
#include "elab.h"
#include <cmath>
using namespace ast;

static const Type* packedTop(const Type* t) { return t; }
// 차원 정보: dim(1부터)에 해당하는 타입을 at에 준다. 반환값은 전체 차원 수
i64 Elab::dimInfo(Type* t, int dim, Type*& at) {
  int n = 0; at = nullptr; Type* q = t; (void)packedTop;
  for (;;) {
    if (q->array() || q->k == Type::PArray) { if (++n == dim) at = q; q = q->el; continue; }
    if (q->k == Type::Str || ((q->k == Type::Enum || q->k == Type::Int || q->k == Type::PStruct) && (q->atom || q->w > 1 || q->k == Type::PStruct))) { if (q->k == Type::Enum && q->el && q->el->k == Type::Int && !q->el->atom) return n; if (++n == dim) at = q; } return n; }
}
BX* Elab::bindSys(Expr* e, Scope* s) {
  const string& n = *e->name; SrcLoc l = e->loc; size_t na = e->a.size(); if (na == 1 && !e->a[0]) na = 0;
  auto need = [&](size_t lo, size_t hi) { if (na < lo || na > hi) { err(l, "%s: wrong number of arguments", n.c_str()); throw CompileError{}; } };
  auto arg = [&](size_t i, Type* want = nullptr) -> BX* { if (!e->a[i]) { return mk(BO::Null, tyVoid, l); } BX* b = bind(e->a[i], s, want); if (b->op == BO::ModR && !b->sym) throw CompileError{}; return b; };
  auto sys = [&](Type* t, vector<BX*> k, bool foldable = false) { BX* b = mk(BO::Sys, t, l, std::move(k)); b->name = e->name; b->sc = s; b->ast = e; return foldable ? fold(b) : b; };
  auto bitsArg = [&](size_t i) { BX* b = arg(i); if (b->ty->isReal()) b = conv(b, tyLongint, l); if (!b->ty->bits()) { err(l, "%s: integral argument expected", n.c_str()); throw CompileError{}; } return b; };
  auto lvArg = [&](size_t i) { BX* b = arg(i); if (!isLv(b)) { err(l, "%s: argument %zu must be a variable", n.c_str(), i + 1); throw CompileError{}; } return b; };
  if (n == "$signed" || n == "$unsigned") { need(1, 1); BX* b = arg(0); if (!b->ty->bits()) { err(l, "%s: integral argument expected", n.c_str()); throw CompileError{}; } return conv(b, tyBits(b->ty->w, n == "$signed", b->ty->four), l, true); }
  if (n == "$time") { need(0, 0); return sys(tyTime, {}); } if (n == "$stime") { need(0, 0); return sys(tyBits(32, false, true), {}); } if (n == "$realtime") { need(0, 0); return sys(tyReal, {}); }
  if (n == "$simtime") return sys(tyTime, {});
  if (n == "$random" || n == "$urandom") { need(0, 1); vector<BX*> k; if (na) { if (n == "$random") k = {lvArg(0)}; else k = {bitsArg(0)}; } return sys(n == "$random" ? tyInteger : tyBits(32, false, false), k); }
  if (n == "$urandom_range") { need(1, 2); vector<BX*> k{bitsArg(0)}; if (na > 1) k.push_back(bitsArg(1)); return sys(tyBits(32, false, false), k); }
  if (n == "$bits") {
    need(1, 1); if (!e->a[0]) throw CompileError{}; int sv = constOnly; constOnly = 0; Type* t = typeOfExprName(e->a[0], s, true); BX* b = nullptr; if (!t) { b = bind(e->a[0], s); t = b->ty; } constOnly = sv; if (b && b->op == BO::ScopeR) { err(l, "$bits: invalid argument"); throw CompileError{}; }
    if (t->isReal()) { err(l, "$bits: a real value is not a bit-stream type"); throw CompileError{}; }
    std::function<i64(Type*)> bw = [&](Type* x) -> i64 { if (x->bits()) return x->w; if (x->isReal()) return x->w; if (x->k == Type::Fixed) { i64 q = bw(x->el); return q < 0 ? -1 : q * x->count(); } if (x->k == Type::Struct) { i64 q = 0, m = 0; for (auto& f : x->f) { i64 z = bw(f.ty); if (z < 0) return -1; q += z; m = std::max(m, z); } return x->isUnion ? m : q; } return -1; };
    i64 w = bw(t); if (w >= 0) return mkConst(Value::mkInt(32, (u64)w), tyInt, l); if (!b) { err(l, "$bits: the type has no fixed size"); throw CompileError{}; } return sys(tyInt, {b}); }
  if (n == "$typename") { need(1, 1); int sv = constOnly; constOnly = 0; Type* t = typeOfExprName(e->a[0], s, true); if (!t) t = bind(e->a[0], s)->ty; constOnly = sv; return mkConst(Value::mkStr(tyName(t)), tyString, l); }
  if (n == "$is_signed") { need(1, 1); BX* b = arg(0); return mkConst(Value::mkInt(1, b->ty->isReal() || (b->ty->bits() && b->ty->sg)), tyBit, l); }
  if (n == "$isunbounded") { need(1, 1); BX* b = arg(0); return mkConst(Value::mkInt(1, b->op == BO::Dollar || (b->sym && b->sym->k == Symbol::Param && b->sym->isConst)), tyBit, l); }
  if (n == "$clog2") { need(1, 1); return sys(tyInteger, {bitsArg(0)}, true); }
  if (n == "$countones" || n == "$onehot" || n == "$onehot0" || n == "$isunknown") { need(1, 1); BX* b = arg(0); if (!b->ty->bits()) b = conv(b, tyBits(1, false, true), l, true); return sys(n == "$countones" ? tyInt : tyBit, {b}, true); }
  if (n == "$countbits") { if (na < 2) need(2, 2); vector<BX*> k; for (size_t i = 0; i < na; i++) { BX* b = bitsArg(i); if (i) b = conv(b, tyLogic, l); k.push_back(b); } return sys(tyInt, k, true); }
  if (n == "$rtoi") { need(1, 1); BX* b = arg(0); return sys(tyInteger, {assignConv(b, tyReal, l)}, true); }
  if (n == "$itor") { need(1, 1); BX* b = arg(0); if (b->ty->isReal()) b = conv(b, tyInteger, l); return conv(assignConv(b, tyReal, l), tyReal, l); }   // 인자는 정수로 바꾼다(반올림)
  if (n == "$realtobits") { need(1, 1); return sys(tyBits(64, false, true), {assignConv(arg(0), tyReal, l)}, true); } if (n == "$shortrealtobits") { need(1, 1); return sys(tyBits(32, false, true), {assignConv(arg(0), tyReal, l)}, true); }
  if (n == "$bitstoreal") { need(1, 1); return sys(tyReal, {conv(bitsArg(0), tyBits(64, false, true), l)}, true); } if (n == "$bitstoshortreal") { need(1, 1); return sys(tyShortReal, {conv(bitsArg(0), tyBits(32, false, true), l)}, true); }
  static const std::map<string, int> math = {{"$ln", 1}, {"$log10", 1}, {"$exp", 1}, {"$sqrt", 1}, {"$floor", 1}, {"$ceil", 1}, {"$sin", 1}, {"$cos", 1}, {"$tan", 1}, {"$asin", 1}, {"$acos", 1}, {"$atan", 1}, {"$sinh", 1}, {"$cosh", 1}, {"$tanh", 1}, {"$asinh", 1}, {"$acosh", 1}, {"$atanh", 1}, {"$pow", 2}, {"$atan2", 2}, {"$hypot", 2}, {"$abs", 1}, {"$min", 2}, {"$max", 2}};
  auto mi = math.find(n); if (mi != math.end()) { need(mi->second, mi->second); vector<BX*> k; for (int i = 0; i < mi->second; i++) k.push_back(assignConv(arg(i), tyReal, l)); return sys(tyReal, k, true); }
  if (n == "$left" || n == "$right" || n == "$low" || n == "$high" || n == "$increment" || n == "$size" || n == "$dimensions" || n == "$unpacked_dimensions") {
    need(1, 2); int sv = constOnly; constOnly = 0; Type* t = typeOfExprName(e->a[0], s, true); BX* b = nullptr; if (!t) { b = bind(e->a[0], s); t = b->ty; } constOnly = sv; Type* at;
    if (n == "$dimensions") return mkConst(Value::mkInt(32, dimInfo(t, 1, at)), tyInteger, l);
    if (n == "$unpacked_dimensions") { i64 c = 0; for (Type* q = t; q->array(); q = q->el) c++; return mkConst(Value::mkInt(32, c), tyInteger, l); }
    i64 d = 1; if (na > 1) { BX* db = bind(e->a[1], s); if (!db->isConst) return sys(tyInteger, {b ? b : mk(BO::TypeR, t, l), db}); if (db->cv.hasX()) return mkConst(Value::mkX(32), tyInteger, l); d = db->cv.toI64(db->ty->sg); }
    i64 nd = dimInfo(t, (int)d, at); if (d < 1 || d > nd || !at) return mkConst(Value::mkX(32), tyInteger, l);
    i64 L = at->l, R = at->r; if (at->k == Type::Enum || at->k == Type::PStruct) { L = at->w - 1; R = 0; }
    if (at->k == Type::Dyn || at->k == Type::Queue || at->k == Type::Str) {
      if (n == "$left" || n == "$low") return mkConst(Value::mkInt(32, 0), tyInteger, l); if (n == "$increment") return mkConst(Value::mkInt(32, (u64)-1), tyInteger, l); if (!b) { err(l, "%s: a dynamic type has no fixed size", n.c_str()); throw CompileError{}; }
      if (d > 1) { return sys(tyInteger, {b, mkConst(Value::mkInt(32, d), tyInt, l)}); } BX* z = mk(BO::Method, tyInt, l, {b}); z->name = intern("size"); return n == "$size" ? z : binop(T::Minus, z, mkConst(Value::mkInt(32, 1), tyInt, l), l); }
    if (at->k == Type::Assoc) { return sys(tyInteger, {b, mkConst(Value::mkInt(32, d), tyInt, l)}); }
    i64 r = n == "$left" ? L : n == "$right" ? R : n == "$low" ? std::min(L, R) : n == "$high" ? std::max(L, R) : n == "$increment" ? (L >= R ? 1 : -1) : std::abs(L - R) + 1; return mkConst(Value::mkInt(32, (u64)r), tyInteger, l); }
  if (n == "$cast") { need(2, 2); BX* d = lvArg(0); BX* v = arg(1, d->ty); bool ok = (d->ty->bits() && (v->ty->bits() || v->ty->isReal() || v->ty->k == Type::Str)) || (d->ty->isReal() && (v->ty->bits() || v->ty->isReal())) || (d->ty->k == Type::Str && (v->ty->k == Type::Str || v->ty->bits())) || (d->ty->k == Type::Class && (v->ty->k == Type::Class || v->ty->k == Type::Null)) || tyEquiv(d->ty, v->ty); if (!ok) { err(l, "$cast: cannot convert %s to %s", tyName(v->ty).c_str(), tyName(d->ty).c_str()); throw CompileError{}; } return sys(tyInt, {d, v}); }
  if (n == "$sformatf" || n == "$psprintf") { vector<BX*> k; for (size_t i = 0; i < na; i++) k.push_back(arg(i)); bool all = !k.empty(); for (BX* x : k) if (!x->isConst) all = false; return sys(tyString, k, all); }
  if (n == "$fopen") { need(1, 2); vector<BX*> k; for (size_t i = 0; i < na; i++) k.push_back(conv(arg(i), tyString, l)); return sys(tyInteger, k); }
  if (n == "$feof" || n == "$fgetc" || n == "$ftell" || n == "$rewind") { need(1, 1); return sys(tyInteger, {bitsArg(0)}); }
  if (n == "$ungetc" || n == "$fputc") { need(2, 2); return sys(tyInteger, {bitsArg(0), bitsArg(1)}); } if (n == "$fseek") { need(3, 3); return sys(tyInteger, {bitsArg(0), bitsArg(1), bitsArg(2)}); }
  if (n == "$fgets") { need(2, 2); return sys(tyInteger, {lvArg(0), bitsArg(1)}); } if (n == "$ferror") { need(1, 2); vector<BX*> k{bitsArg(0)}; if (na > 1) k.push_back(lvArg(1)); return sys(tyInteger, k); }
  if (n == "$fscanf" || n == "$sscanf") { if (na < 2) need(2, 2); vector<BX*> k{n[1] == 'f' ? bitsArg(0) : conv(arg(0), tyString, l), conv(arg(1), tyString, l)}; for (size_t i = 2; i < na; i++) k.push_back(lvArg(i)); return sys(tyInteger, k); }
  if (n == "$fread") { need(2, 4); vector<BX*> k{lvArg(0), bitsArg(1)}; for (size_t i = 2; i < na; i++) k.push_back(arg(i)); return sys(tyInteger, k); }
  if (n == "$countdrivers") {
    need(1, 6); vector<BX*> k; for (size_t i = 0; i < na; i++) k.push_back(i ? lvArg(i) : arg(0)); Signal* q; u32 lf, w; i64 ls; bool p; if (!k[0]->ty->bits() || k[0]->ty->w != 1 || !sigRef(k[0], q, lf, ls, w, p)) { err(l, "$countdrivers: the first argument must be a scalar net or a bit of a net"); throw CompileError{}; }
    BX* r = k[0]; while (!r->k.empty()) r = r->k[0]; if (r->sym && r->sym->k != Symbol::Net) { err(l, "$countdrivers: '%s' is not a net", r->sym->name->c_str()); throw CompileError{}; } return sys(tyInteger, k); }
  if (n == "$test$plusargs") { need(1, 1); return sys(tyInteger, {conv(arg(0), tyString, l)}); } if (n == "$value$plusargs") { need(2, 2); return sys(tyInteger, {conv(arg(0), tyString, l), lvArg(1)}); }
  if (n == "$system") { need(0, 1); vector<BX*> k; if (na) k.push_back(conv(arg(0), tyString, l)); return sys(tyInt, k); } if (n == "$getenv") { need(1, 1); return sys(tyString, {conv(arg(0), tyString, l)}); }
  if (n.rfind("$dist_", 0) == 0) { size_t c = n == "$dist_chi_square" || n == "$dist_exponential" || n == "$dist_poisson" || n == "$dist_t" ? 2 : 3; need(c, c); vector<BX*> k{lvArg(0)}; for (size_t i = 1; i < na; i++) k.push_back(conv(assignConv(arg(i), tyInteger, l), tyInteger, l)); return sys(tyInteger, k); }
  if (n == "$q_full") { need(2, 2); return sys(tyInteger, {bitsArg(0), lvArg(1)}); }
  if (n == "$sampled") { need(1, 1); BX* b = arg(0); return sys(b->ty, {b}); }
  if (n == "$past" || n == "$rose" || n == "$fell" || n == "$stable" || n == "$changed" || n == "$past_gclk" || n == "$rose_gclk" || n == "$fell_gclk" || n == "$stable_gclk" || n == "$changed_gclk" || n == "$future_gclk" || n == "$rising_gclk" || n == "$falling_gclk" || n == "$steady_gclk" || n == "$changing_gclk") {
    if (na < 1) need(1, 4); BX* b = arg(0); vector<BX*> k{b}; return sampledFn(e, s, b); }
  if (n == "$get_coverage") { need(0, 0); return mkConst(Value::mkReal(0), tyReal, l); }   // covergroup이 아직 없다
  if (n == "$coverage_get" || n == "$coverage_get_max" || n == "$coverage_control" || n == "$coverage_merge" || n == "$coverage_save") {   // 40.3.2: 코드 커버리지가 없으므로 SV_COV_NOCOV(0)
    size_t c = n == "$coverage_control" ? 4 : n == "$coverage_get" || n == "$coverage_get_max" ? 3 : 2; need(c, c); for (size_t i = 0; i + (c == 2 ? 1 : 2) < c; i++) bitsArg(i); if (c > 2) bitsArg(c - 2);
    BX* t = e->a[c - 1] ? nameRef(e->a[c - 1], s) : nullptr; if (!t || !(t->op == BO::ScopeR || t->ty->k == Type::Str || t->ty->bits())) { err(l, "%s: the last argument must be %s", n.c_str(), c == 2 ? "a name" : "a module name or an instance"); throw CompileError{}; }
    warnAt(l, "%s: code coverage is not supported, returning SV_COV_NOCOV", n.c_str()); return mkConst(Value::mkInt(32, 0), tyInt, l); }
  if (n == "$assertcontrol") { return sys(tyInt, {}); }
  if (n == "$get_initial_random_seed") return sys(tyInt, {});
  if (n == "$inferred_disable") { return s->defDisable ? bind(s->defDisable, s) : mkConst(Value::mkInt(1, 0), tyBit, l); }
  if (n[1] == '_' || n == "$mbox" ) { vector<BX*> k; for (size_t i = 0; i < na; i++) k.push_back(arg(i)); Type* rt = preludeType(n, k, s); if (rt) return sys(rt, k); }
  err(l, "unknown system function '%s'", n.c_str()); throw CompileError{};
}

// ---------------------------------------------------------------- 메서드
WithInfo* Elab::bindWith(Expr* call, Type* el, Type* idxTy, Scope* s) {
  static const Atom aItem = intern("item"); WithInfo* w = new WithInfo; if (!call || !call->with) return nullptr; Atom nm = aItem;
  if (call->a.size() > 1 && call->a[1]) { if (call->a[1]->k != EK::Ident) { err(call->loc, "iterator name expected"); throw CompileError{}; } nm = call->a[1]->name; }
  w->it = new Signal; w->it->ty = el; w->it->v = defVal(el); w->ix = new Signal; w->ix->ty = idxTy; w->ix->v = defVal(idxTy);
  Scope* sc = new Scope; sc->ref = 1; sc->otype = OT_SCOPE; sc->k = Scope::Block; sc->lex = s; sc->mod = s->mod; sc->parent = s; sc->unitExp = s->unitExp; sc->precExp = s->precExp; Symbol* y = new Symbol; y->k = Symbol::Var; y->name = nm; y->state = 2; y->sc = sc; y->ty = el; y->sig = w->it; BX* a = mk(BO::Sig, el, call->loc); a->sig = w->it; a->sym = y; a->aux = w->ix; y->alias = a; sc->syms[nm] = y;
  if (call->a.size() > 2 && call->a[2] && call->a[2]->k == EK::Ident) { Symbol* z = new Symbol; z->k = Symbol::Var; z->name = call->a[2]->name; z->state = 2; z->sc = sc; z->ty = idxTy; z->sig = w->ix; BX* b = mk(BO::Sig, idxTy, call->loc); b->sig = w->ix; b->sym = z; z->alias = b; sc->syms[z->name] = z; }
  struct Ix { vector<BX*>& v; ~Ix() { v.pop_back(); } } pop{withIx}; BX* xb = mk(BO::Sig, idxTy, call->loc); xb->sig = w->ix; xb->sym = y; withIx.push_back(xb); w->e = bind(call->with, sc); return w;
}
BX* Elab::bindArrMethod(BX* o, const string& n, Expr* call, Scope* s) {
  Type* t = o->ty; SrcLoc l = call ? call->loc : o->loc; size_t na = call ? call->a.size() - 1 : 0; if (na == 1 && !call->a[1]) na = 0;
  auto need = [&](size_t lo, size_t hi) { if (na < lo || na > hi) { err(l, "%s(): wrong number of arguments", n.c_str()); throw CompileError{}; } };
  auto m = [&](Type* rt, vector<BX*> k) { k.insert(k.begin(), o); BX* b = mk(BO::Method, rt, l, k); b->name = intern(n); b->sc = s; return b; }; auto idx = [&](size_t i) { BX* b = bind(call->a[i], s); return assignConv(b, tyInteger, l, "index"); }; auto el = [&](size_t i) { return assignConv(bind(call->a[i], s, t->el), t->el, l, "element"); };
  bool q = t->k == Type::Queue, dyn = t->k == Type::Dyn, as = t->k == Type::Assoc; Type* ixT = as ? (t->key ? t->key : tyInt) : tyInt;
  if (n == "size" || (n == "num" && as)) { need(0, 0); if (t->k == Type::Fixed) return mkConst(Value::mkInt(32, t->count()), tyInt, l); return m(tyInt, {}); }
  if (n == "delete" && (q || dyn || as)) { need(0, dyn ? 0 : 1); if (!na) return m(tyVoid, {}); return m(tyVoid, {as ? (t->key ? assignConv(bind(call->a[1], s), t->key, l) : bind(call->a[1], s)) : idx(1)}); }
  if (q) {
    if (n == "push_back" || n == "push_front") { need(1, 1); return m(tyVoid, {el(1)}); } if (n == "pop_back" || n == "pop_front") { need(0, 0); return m(t->el, {}); } if (n == "insert") { need(2, 2); return m(tyVoid, {idx(1), el(2)}); } }
  if (as) {
    if (n == "exists") { need(1, 1); BX* k = bind(call->a[1], s); if (t->key) k = assocKey(k, t->key, l); return m(tyInt, {k}); }
    if (n == "first" || n == "last" || n == "next" || n == "prev") { need(1, 1); BX* k = bind(call->a[1], s); if (!isLv(k)) { err(l, "%s(): argument must be a variable", n.c_str()); throw CompileError{}; } if (!t->key) { err(l, "%s() is not allowed on a wildcard associative array", n.c_str()); throw CompileError{}; } if (t->key->k == Type::Str ? k->ty->k != Type::Str : !k->ty->bits()) { err(l, "%s(): argument type does not match the index type", n.c_str()); throw CompileError{}; } return m(tyInt, {k}); } }
  auto withM = [&](Type* rt, bool useWithTy) { WithInfo* w = bindWith(call, t->el, ixT, s); if (w && useWithTy) rt = w->e->ty; BX* b = m(rt, {}); b->aux = w; return b; };
  bool ordered = !as;
  if (n == "find" || n == "find_first" || n == "find_last") { if (!call || !call->with) { err(l, "%s() needs a 'with' clause", n.c_str()); throw CompileError{}; } BX* b = withM(tyArr(Type::Queue, t->el), false); toBool(((WithInfo*)b->aux)->e); return b; }
  if (n == "find_index" || n == "find_first_index" || n == "find_last_index") { if (!call || !call->with) { err(l, "%s() needs a 'with' clause", n.c_str()); throw CompileError{}; } BX* b = withM(tyArr(Type::Queue, ixT), false); toBool(((WithInfo*)b->aux)->e); return b; }
  if (n == "min" || n == "max" || n == "unique") return withM(tyArr(Type::Queue, t->el), false); if (n == "unique_index") return withM(tyArr(Type::Queue, ixT), false);
  if (n == "sum" || n == "product" || n == "and" || n == "or" || n == "xor") { BX* b = withM(t->el, true); if (!b->ty->bits() && !(b->ty->isReal() && (n == "sum" || n == "product"))) { err(l, "%s() needs integral elements", n.c_str()); throw CompileError{}; } return b; }
  if ((n == "sort" || n == "rsort") && ordered) { if (!isLv(o)) { err(l, "%s() needs a variable", n.c_str()); throw CompileError{}; } return withM(tyVoid, false); } if ((n == "reverse" || n == "shuffle") && ordered) { need(0, 0); if (call && call->with) { err(l, "%s() cannot have a 'with' clause", n.c_str()); throw CompileError{}; } return m(tyVoid, {}); }
  if (n == "map" && ordered) { WithInfo* w = bindWith(call, t->el, ixT, s); if (!w) { err(l, "map() needs a 'with' clause"); throw CompileError{}; } BX* b = m(tyArr(Type::Queue, w->e->ty), {}); b->aux = w; return b; }
  err(l, "array has no method '%s'", n.c_str()); throw CompileError{};
}
BX* Elab::bindStrMethod(BX* o, const string& n, Expr* call, Scope* s) {
  SrcLoc l = call ? call->loc : o->loc; size_t na = call ? call->a.size() - 1 : 0; if (na == 1 && !call->a[1]) na = 0; struct D { const char* args; Type* ret; };
  static const std::map<string, D> m = {{"len", {"", tyInt}}, {"putc", {"ii", tyVoid}}, {"getc", {"i", tyByte}}, {"toupper", {"", tyString}}, {"tolower", {"", tyString}}, {"compare", {"s", tyInt}}, {"icompare", {"s", tyInt}}, {"substr", {"ii", tyString}}, {"atoi", {"", tyInteger}}, {"atohex", {"", tyInteger}}, {"atooct", {"", tyInteger}}, {"atobin", {"", tyInteger}}, {"atoreal", {"", tyReal}}, {"itoa", {"I", tyVoid}}, {"hextoa", {"I", tyVoid}}, {"octtoa", {"I", tyVoid}}, {"bintoa", {"I", tyVoid}}, {"realtoa", {"r", tyVoid}}};
  auto it = m.find(n); if (it == m.end()) { err(l, "string has no method '%s'", n.c_str()); throw CompileError{}; } if (strlen(it->second.args) != na) { err(l, "%s(): wrong number of arguments", n.c_str()); throw CompileError{}; }
  BX* b = mk(BO::Method, it->second.ret, l, {o}); b->name = intern(n); for (size_t i = 0; i < na; i++) { char a = it->second.args[i]; BX* k = bind(call->a[i + 1], s); b->k.push_back(assignConv(k, a == 'i' ? tyInt : a == 'I' ? tyInteger : a == 's' ? tyString : tyReal, l, "argument")); }
  if (it->second.ret->k == Type::Void) { if (!isLv(o)) { err(l, "%s() needs a string variable", n.c_str()); throw CompileError{}; } return b; } return fold(b);
}
BX* Elab::enumMethod(BX* b, Atom name, Expr* call, Scope* s) {
  const string& n = *name; SrcLoc l = call ? call->loc : b->loc; Type* t = b->ty; if (t->en.empty()) { err(l, "enum has no members"); throw CompileError{}; }
  if (n == "first") return mkConst(t->en.front().v, t, l); if (n == "last") return mkConst(t->en.back().v, t, l); if (n == "num") return mkConst(Value::mkInt(32, t->en.size()), tyInt, l);
  if (n == "name" || n == "next" || n == "prev") { vector<BX*> k{b}; if (call && call->a.size() > 1 && call->a[1]) { if (n == "name") { err(l, "name() takes no arguments"); throw CompileError{}; } k.push_back(assignConv(bind(call->a[1], s), tyBits(32, false, false), l)); } BX* r = mk(BO::Method, n == "name" ? tyString : t, l, k); r->name = name; return fold(r); }
  err(l, "enum has no method '%s'", n.c_str()); throw CompileError{};
}
BX* Elab::bindMethod(BX* o, Atom name, Expr* call, Scope* s) {
  Type* t = o->ty; const string& n = *name; SrcLoc l = call ? call->loc : o->loc;
  if (n == "rand_mode" || n == "constraint_mode" || (n == "randomize" && t->k == Type::Class) || (t->k == Type::Class && (n == "srandom" || n == "get_randstate" || n == "set_randstate"))) return randMethod(o, n, call, s);
  if (o->op == BO::ScopeR && !o->sc && o->sym) { if (n == "size") return mkConst(Value::mkInt(32, o->sym->arr.size()), tyInt, l); }
  if (o->op == BO::TypeR || o->op == BO::ScopeR || o->op == BO::ModR) { err(l, "'%s' cannot be used here", n.c_str()); throw CompileError{}; }
  if (t->k == Type::Enum) return enumMethod(o, name, call, s); if (t->k == Type::Str) return bindStrMethod(o, n, call, s); if (t->array()) return bindArrMethod(o, n, call, s);
  if (t->k == Type::Event && n == "triggered") { BX* b = mk(BO::Method, tyBit, l, {o}); b->name = name; return b; }
  if (t->k == Type::CoverG) return coverMethod(o, n, call, s);
  err(l, "%s has no member '%s'", tyName(t).c_str(), n.c_str()); throw CompileError{};
}
