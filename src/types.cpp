// 타입 생성과 비교, 이름 탐색, 심볼 해석
#include "elab.h"
#include <cmath>
using namespace ast;
bool ordered(const Symbol* y);

static Type* mkTy(Type::K k, u32 w = 1, bool sg = false, bool four = true, T kw = T::Eof, bool atom = false) { Type* t = new Type; t->k = k; t->w = w; t->sg = sg; t->four = four; t->kw = kw; t->atom = atom; if (atom) { t->l = w - 1; t->r = 0; } return t; }
Type *tyInt = mkTy(Type::Int, 32, true, false, T::kw_int, true), *tyInteger = mkTy(Type::Int, 32, true, true, T::kw_integer, true), *tyReal = mkTy(Type::Real, 64), *tyShortReal = mkTy(Type::ShortReal, 32), *tyString = mkTy(Type::Str, 0), *tyVoid = mkTy(Type::Void, 0),
  *tyEvent = mkTy(Type::Event, 0), *tyChandle = mkTy(Type::Chandle, 0), *tyNull = mkTy(Type::Null, 0), *tyBit = mkTy(Type::Int, 1, false, false, T::kw_bit), *tyLogic = mkTy(Type::Int, 1, false, true, T::kw_logic), *tyTime = mkTy(Type::Int, 64, false, true, T::kw_time, true),
  *tyByte = mkTy(Type::Int, 8, true, false, T::kw_byte, true), *tyUntyped = mkTy(Type::Untyped, 0), *tyLongint = mkTy(Type::Int, 64, true, false, T::kw_longint, true), *tyShortint = mkTy(Type::Int, 16, true, false, T::kw_shortint, true);

Type* tyPA(Type* el, i64 l, i64 r, bool sg) { Type* t = new Type; t->k = Type::PArray; t->el = el; t->l = l; t->r = r; t->four = el->four; t->sg = sg; t->w = el->w * t->count(); return t; }
Type* tyBits(u32 w, bool sg, bool four) {
  static std::unordered_map<u64, Type*> m; if (w == 1 && !sg) return four ? tyLogic : tyBit;
  Type*& t = m[(u64)w << 2 | sg << 1 | four]; if (!t) { if (w == 1) t = mkTy(Type::Int, 1, sg, four, four ? T::kw_logic : T::kw_bit); else t = tyPA(four ? tyLogic : tyBit, (i64)w - 1, 0, sg); } return t;
}
Type* tyArr(Type::K k, Type* el, i64 l, i64 r, Type* key, i64 mx) {
  Type* t = new Type; t->k = k; t->el = el; t->l = l; t->r = r; t->key = key; t->maxSize = mx; t->w = 0; t->four = el->four; if (k == Type::Fixed) t->leaves = el->leaves * t->count(); return t;
}
bool tyMatch(const Type* a, const Type* b) {   // 일치하는 타입 (6.22.1). 동등보다 좁다: 범위까지 같아야 하고, enum과 struct는 같은 선언이어야 한다
  if (a == b) return true; if (!a || !b) return false; if (a->k == Type::Enum || b->k == Type::Enum || a->k == Type::PStruct || b->k == Type::PStruct || a->k == Type::Struct || b->k == Type::Struct) return false;
  auto range = [](const Type* t, i64& l, i64& r) { if (t->k == Type::Int && t->l == t->r) { l = (i64)t->w - 1; r = 0; } else { l = t->l; r = t->r; } };
  if (a->bits() && b->bits()) { i64 al, ar, bl, br; range(a, al, ar); range(b, bl, br); return a->w == b->w && a->sg == b->sg && a->four == b->four && al == bl && ar == br && (a->k != Type::PArray || b->k != Type::PArray || tyMatch(a->el, b->el)); }
  if (a->k != b->k) return false; if (a->k == Type::Fixed) return a->l == b->l && a->r == b->r && tyMatch(a->el, b->el);
  if (a->k == Type::Dyn) return tyMatch(a->el, b->el); if (a->k == Type::Queue) return a->maxSize == b->maxSize && tyMatch(a->el, b->el); if (a->k == Type::Assoc) return (!a->key) == (!b->key) && (!a->key || tyMatch(a->key, b->key)) && tyMatch(a->el, b->el);
  return tyEquiv(a, b);
}
bool tyEquiv(const Type* a, const Type* b) {
  if (a == b) return true; if (!a || !b) return false;
  if (a->bits() && b->bits()) { if (a->k == Type::Enum || b->k == Type::Enum) return false; return a->w == b->w && a->sg == b->sg && a->four == b->four; }
  if (a->k != b->k) return false;
  switch (a->k) {
    case Type::Fixed: return a->count() == b->count() && tyEquiv(a->el, b->el);
    case Type::Dyn: case Type::Queue: return tyEquiv(a->el, b->el);
    case Type::Assoc: return (!a->key) == (!b->key) && (!a->key || tyEquiv(a->key, b->key)) && tyEquiv(a->el, b->el);
    case Type::Struct: return false; case Type::Class: return a->cls == b->cls; case Type::VIf: return a->ifc == b->ifc;
    default: return true;
  }
}
string tyName(const Type* t) {
  if (!t) return "<none>";
  if (t->name) return *t->name;
  auto rng = [&] { return "[" + std::to_string(t->l) + ":" + std::to_string(t->r) + "]"; };
  switch (t->k) {
    case Type::Int: { string s = tokName(t->kw); if (t->atom) { bool def = t->kw != T::kw_time; if (t->sg != def) s += t->sg ? " signed" : " unsigned"; } else if (t->sg) s += " signed"; return s; }
    case Type::Enum: { string s = "enum "; if (t->el) s += tyName(t->el); s += "{"; for (size_t i = 0; i < t->en.size(); i++) { if (i) s += ","; s += *t->en[i].name + "=" + std::to_string(t->w) + "'" + (t->sg ? "s" : "") + "d" + wv::dec(t->en[i].v.words(), t->en[i].v.w, t->sg); } return s + "}"; }
    case Type::PStruct: case Type::Struct: { string s = t->isUnion ? "union" : "struct"; if (t->k == Type::PStruct) s += " packed"; s += "{"; for (auto& f : t->f) s += tyName(f.ty) + " " + *f.name + ";"; return s + "}"; }
    case Type::PArray: { const Type* e = t; string d; while (e->k == Type::PArray && !(e != t && e->name)) { d += "[" + std::to_string(e->l) + ":" + std::to_string(e->r) + "]"; e = e->el; } string s = tyName(e); if (t->sg) s += " signed"; return s + d; }
    case Type::Real: return "real"; case Type::ShortReal: return "shortreal"; case Type::Str: return "string"; case Type::Chandle: return "chandle"; case Type::Event: return "event"; case Type::Void: return "void"; case Type::Null: return "null"; case Type::Untyped: return "untyped";
    case Type::Fixed: case Type::Dyn: case Type::Queue: case Type::Assoc: { const Type* e = t; string d; for (; e->array() && !(e != t && e->name); e = e->el) d += e->k == Type::Fixed ? "[" + std::to_string(e->l) + ":" + std::to_string(e->r) + "]" : e->k == Type::Dyn ? "[]" : e->k == Type::Queue ? "[$" + (e->maxSize > 0 ? ":" + std::to_string(e->maxSize - 1) : "") + "]" : "[" + (e->key ? tyName(e->key) : "*") + "]"; return tyName(e) + "$" + d; }
    case Type::Class: return t->cls ? "class " + t->cls->specName : "class"; case Type::VIf: return "virtual " + *t->ifc->name; case Type::CoverG: return "covergroup"; case Type::IfInst: return *t->ifc->name;
  }
  (void)rng; return "?";
}
string tyKey(const Type* t) {   // 특수화 구분용 유일 문자열
  if (t->k == Type::Enum || t->k == Type::Struct || t->k == Type::PStruct || t->k == Type::CoverG) return strf("%p", (void*)t);
  if (t->k == Type::Class) return strf("C%d", t->cls->id); if (t->k == Type::VIf) return strf("V%p%p", (void*)t->ifc, (void*)t->modport);
  if (t->array()) return tyKey(t->el) + strf("[%d,%ld,%ld", t->k, (long)t->l, (long)t->r) + (t->key ? tyKey(t->key) : "") + "]";
  if (t->bits()) { if (t->k == Type::PArray && (t->el->k == Type::Enum || t->el->k == Type::PStruct || t->el->k == Type::PArray)) return tyKey(t->el) + strf("P%ld,%ld,%d", (long)t->l, (long)t->r, t->sg); return strf("%d%d%d,%ld,%ld", t->w, t->sg, t->four, (long)t->l, (long)t->r); }
  return strf("k%d", t->k);
}
Value defVal(const Type* t) {
  switch (t->k) {
    case Type::Int: case Type::Enum: case Type::PArray: case Type::PStruct: return t->four ? Value::mkX(t->w) : Value::mkInt(t->w, 0);
    case Type::Real: case Type::ShortReal: return Value::mkReal(0); case Type::Str: return Value::mkStr("");
    case Type::Event: return Value::mkObj(new EventObj);
    case Type::Class: case Type::VIf: case Type::Null: case Type::Chandle: case Type::CoverG: return Value::mkObj(nullptr);
    case Type::Fixed: { Agg* g = new Agg(Agg::Fixed); u32 n = t->count(); g->v.reserve(n); if (t->el->k == Type::Event || t->el->aggr()) for (u32 i = 0; i < n; i++) g->v.push_back(defVal(t->el)); else g->v.assign(n, defVal(t->el)); return Value::mkAgg(g); }
    case Type::Struct: { Agg* g = new Agg(Agg::Struct); for (auto& f : t->f) { g->v.push_back(defVal(f.ty)); if (f.init && gElab) { Value v = gElab->constVal(f.init, f.scope, f.ty); if (v.k != VK::None) g->v.back() = std::move(v); } } if (t->isUnion) { g->v.push_back(Value::mkInt(32, 0)); g->ut = t; } return Value::mkAgg(g); }
    case Type::Dyn: return Value::mkAgg(new Agg(Agg::Dyn)); case Type::Queue: return Value::mkAgg(new Agg(Agg::Queue));
    case Type::Assoc: { Agg* g = new Agg(Agg::Assoc); g->m = new std::map<AKey, Value>; return Value::mkAgg(g); }
    default: return Value();
  }
}
Value defValZ(const Type* t) {
  if (t->bits()) return Value::mkZ(t->w);
  if (t->k == Type::Fixed) { Agg* g = new Agg(Agg::Fixed); g->v.assign(t->count(), defValZ(t->el)); return Value::mkAgg(g); }
  if (t->k == Type::Struct) { Agg* g = new Agg(Agg::Struct); for (auto& f : t->f) g->v.push_back(defValZ(f.ty)); if (t->isUnion) { g->v.push_back(Value::mkInt(32, 0)); g->ut = t; } return Value::mkAgg(g); }
  return defVal(t);
}

void Elab::err(SrcLoc l, const char* fmt, ...) {
  char b[1024]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  if (quietBind) throw CompileError{};
  errorAt(l, "%s", b);
}

// ---------------------------------------------------------------- 타입 지정자
static void checkWidth(Elab* e, u64 w, SrcLoc l) { if (w > (1u << 24)) { e->err(l, "vector is too wide (%lu bits)", (unsigned long)w); throw CompileError{}; } }

Type* Elab::applyDim(Type* t, const Dim& d, Scope* s, bool packed) {
  SrcLoc l = d.l ? d.l->loc : SrcLoc{};
  switch (d.k) {
    case Dim::Range: {
      Value a = constVal(d.l, s), b = constVal(d.r, s); if (a.k != VK::Int || b.k != VK::Int || a.hasX() || b.hasX()) { err(l, "range bounds must be constant integers"); return t; }
      BX* ba = bind(d.l, s); BX* bb = bind(d.r, s); i64 x = a.toI64(ba->ty->sg), y = b.toI64(bb->ty->sg); if (!ba->ty->sg && a.w == 32) x = (i32)a.a; if (!bb->ty->sg && b.w == 32) y = (i32)b.a;
      if (packed) { if (!t->bits()) { err(l, "packed dimension on a non-integral type"); return t; } u64 n = (x > y ? x - y : y - x) + 1; checkWidth(this, n * t->w, l); return tyPA(t, x, y, false); }
      u64 n = (x > y ? x - y : y - x) + 1; if (n * t->leaves > (1u << 28)) { err(l, "array is too large"); throw CompileError{}; }
      return tyArr(Type::Fixed, t, x, y);
    }
    case Dim::Size: {
      if (Type* k = packed ? nullptr : typeOfExprName(d.l, s, true)) return tyArr(Type::Assoc, t, 0, 0, k);
      if (packed) { err(l, "packed dimension must be a range"); return t; }
      Value v = constVal(d.l, s); if (v.k != VK::Int || v.hasX()) { err(l, "array size must be a constant integer"); return t; }
      i64 n = v.toI64(bind(d.l, s)->ty->sg); if (n <= 0) { err(l, "array size must be positive"); return t; }
      if ((u64)n * t->leaves > (1u << 28)) { err(l, "array is too large"); throw CompileError{}; }
      return tyArr(Type::Fixed, t, 0, n - 1);
    }
    case Dim::Unsized: if (packed) { err(l, "packed dimension must have a range"); return t; } return tyArr(Type::Dyn, t);
    case Dim::Queue: { if (packed) { err(l, "packed dimension must have a range"); return t; } i64 mx = -1; if (d.l) { mx = constInt(d.l, s); if (mx < 0) err(l, "queue bound must not be negative"); mx++; } return tyArr(Type::Queue, t, 0, 0, nullptr, mx); }
    case Dim::AssocStar: return tyArr(Type::Assoc, t);
    case Dim::AssocType: { Type* k = type(d.t, s); if (k->isReal()) { err(d.t->loc, "an associative array cannot have a real index type"); throw CompileError{}; } return tyArr(Type::Assoc, t, 0, 0, k); }
  }
  return t;
}
Type* Elab::typeDims(Type* t, const vector<Dim>& d, Scope* s, bool packed) { for (size_t i = d.size(); i-- > 0;) t = applyDim(t, d[i], s, packed); return t; }

Type* Elab::enumType(TypeSpec* t, Scope* s) {
  Type* e = new Type; typeCache[{t, s}] = e; e->k = Type::Enum; e->el = t->base ? type(t->base, s) : tyInt;
  if (t->base && t->base->k == TypeSpec::Implicit && t->base->packed.empty() && !t->base->sign) e->el = tyInt;
  if (!e->el->bits() || e->el->k == Type::PStruct || e->el->k == Type::Enum) { err(t->loc, "enum base type must be an integer type"); e->el = tyInt; }
  if (e->el->k == Type::PArray && e->el->el->w > 1) err(t->loc, "enum base type can have only one packed dimension");
  if (e->el->k == Type::Enum) e->el = e->el->el;
  e->w = e->el->w; e->sg = e->el->sg; e->four = e->el->four; e->l = e->w - 1;
  Value cur = Value::mkInt(e->w, 0); bool first = true, prevX = false; std::unordered_map<Atom, int> seen; vector<Value> used;
  for (EnumItem& it : t->items) {
    i64 lo = 0, hi = 0; bool rng = it.lo != nullptr; if (rng) { lo = constInt(it.lo, s); if (it.hi) hi = constInt(it.hi, s); else { hi = lo - 1; lo = 0; if (hi < 0) { err(it.loc, "enum range must be positive"); continue; } } }
    for (i64 i = lo;; i += hi >= lo ? 1 : -1) {
      if (it.val && i == lo) {
        BX* b = bind(it.val, s); if (!b->isConst || !b->ty->bits()) { err(it.loc, "enum value for '%s' must be a constant integer", it.name->c_str()); break; }
        Value v = evalConst(conv(b, tyBits(std::max<u32>(b->ty->w, e->w), b->ty->sg, true), it.loc));
        // 넘치는 값 검사: 크기가 정해진 리터럴은 폭이 같아야 한다
        if (b->ty->w > e->w || (b->isLit && !b->unsized && b->ty->w != e->w)) { bool bad = b->isLit && !b->unsized && b->ty->w != e->w; for (u32 k = e->w; k < v.w && !bad; k++) { V2 x = wv::bit(v.words(), v.w, k); V2 sb = e->sg ? wv::bit(v.words(), v.w, e->w - 1) : V2{0, 0}; if (x.a != sb.a || x.b) bad = true; } if (bad) err(it.loc, "enum value for '%s' does not fit in %u bits", it.name->c_str(), e->w); }
        if (b->ty->sg && (b->ty->w != e->w || b->unsized) && !e->sg && !v.hasX() && b->cv.toI64(true) < 0) err(it.loc, "negative value for unsigned enum '%s'", it.name->c_str());
        u64* t2 = WTMP(e->w); wv::resize(t2, e->w, v.words(), v.w, b->ty->sg); cur = Value::mkWide(e->w, t2); prevX = cur.hasX(); if (prevX && !e->four) err(it.loc, "x/z enum value requires a 4-state base type");
      } else if (!first) {
        if (prevX) { err(it.loc, "enum name '%s' after an x/z value needs an explicit value", it.name->c_str()); }
        u64* one = WTMP(e->w); wv::zero(one, e->w); one[0] = 1; u64* r = WTMP(e->w); wv::add(r, cur.words(), one, e->w); Value nx = Value::mkWide(e->w, r);
        if (wv::cmp(nx.words(), cur.words(), e->w, e->sg) <= 0) err(it.loc, "enum value for '%s' overflows", it.name->c_str()); cur = nx;
      }
      first = false; Atom n = rng ? intern(*it.name + std::to_string(i)) : it.name;
      for (Value& u : used) if (wv::same(u.words(), cur.words(), e->w)) { err(it.loc, "duplicate enum value for '%s'", n->c_str()); break; }
      used.push_back(cur); e->en.push_back({n, cur}); if (i == hi) break;
    }
  }
  return e;
}
Type* Elab::structType(TypeSpec* t, Scope* s) {
  Type* e = new Type; typeCache[{t, s}] = e; e->k = t->isPacked ? Type::PStruct : Type::Struct; e->isUnion = t->isUnion; e->tagged = t->tagged; e->four = false; e->w = 0; e->sg = t->sign == 1; std::unordered_set<Atom> names;
  if (t->isPacked && !t->isUnion && false) {}
  for (VarDecl* m : t->members) {
    Field f; f.name = m->name; f.loc = m->loc; f.ty = typeDims(type(m->type, s, true), m->dims, s, false); f.init = m->init; f.scope = s; f.rand = m->rand; f.randc = m->randc; if ((m->rand || m->randc) && (t->isPacked || t->isUnion)) err(m->loc, "member '%s' of a %s cannot be rand", m->name->c_str(), t->isUnion ? "union" : "packed structure"); if (!names.insert(m->name).second) err(m->loc, "duplicate member '%s'", m->name->c_str());
    if (f.ty->k == Type::Void && !t->tagged) err(m->loc, "member '%s' has void type", m->name->c_str());
    if (t->isPacked) { if (!f.ty->bits() && f.ty->k != Type::Void) { err(m->loc, "member '%s' of a packed struct must be a packed type", m->name->c_str()); f.ty = tyLogic; } if (m->init) err(m->loc, "packed struct member '%s' cannot have a default value", m->name->c_str());
      e->four |= f.ty->four && f.ty->k != Type::Void; }
    if (f.init && t->isUnion) err(m->loc, "union member '%s' cannot have a default value", m->name->c_str());
    e->f.push_back(f);
  }
  if (t->isPacked) {
    u32 w = 0; if (t->isUnion) { for (auto& f : e->f) { u32 fw = f.ty->k == Type::Void ? 0 : f.ty->w; if (w && fw != w && !t->tagged && !t->soft) err(f.loc, "packed union members must have the same width"); w = std::max(w, fw); } if (t->tagged) { u32 tb = 0; while ((1u << tb) < e->f.size()) tb++; e->l = w; w += tb; } }
    else { u64 tw = 0; for (auto& f : e->f) tw += f.ty->w; checkWidth(this, tw, t->loc); w = (u32)tw; u32 off = w; for (auto& f : e->f) { off -= f.ty->w; f.off = off; } }
    e->w = w ? w : 1; if (!t->tagged) { e->l = e->w - 1; e->r = 0; }
  } else { u32 off = 0; for (auto& f : e->f) { f.off = off; off += f.ty->leaves; } if (e->isUnion) off++; e->leaves = std::max(1u, off); }
  return e;
}

Type* Elab::type(TypeSpec* t, Scope* s, bool allowVoid) {
  auto it = typeCache.find({t, s}); if (it != typeCache.end()) return it->second;
  Type* r = nullptr;
  switch (t->k) {
    case TypeSpec::Implicit: {
      r = tyLogic; if (t->packed.empty()) r = t->sign == 1 ? tyBits(1, true, true) : tyLogic; else { r = typeDims(tyLogic, t->packed, s, true); r->sg = t->sign == 1; } break; }
    case TypeSpec::Builtin: switch (t->kw) {
      case T::kw_bit: case T::kw_logic: case T::kw_reg: { bool four = t->kw != T::kw_bit; Type* b = four ? tyLogic : tyBit; if (t->packed.empty()) r = tyBits(1, t->sign == 1, four); else { r = typeDims(b, t->packed, s, true); r->sg = t->sign == 1; } break; }
      case T::kw_byte: r = tyByte; break; case T::kw_shortint: r = tyShortint; break; case T::kw_int: r = tyInt; break; case T::kw_longint: r = tyLongint; break; case T::kw_integer: r = tyInteger; break; case T::kw_time: r = tyTime; break;
      case T::kw_real: case T::kw_realtime: r = tyReal; break; case T::kw_shortreal: r = tyShortReal; break; case T::kw_string: r = tyString; break; case T::kw_chandle: r = tyChandle; break; case T::kw_event: r = tyEvent; break; case T::kw_untyped: r = tyUntyped; break;
      case T::kw_void: if (!allowVoid) err(t->loc, "void is not allowed here"); r = tyVoid; break;
      default: r = tyLogic; }
      if (r->atom && t->sign && (t->sign == 1) != r->sg) { static std::map<std::pair<T, int>, Type*> m; Type*& q = m[{t->kw, t->sign}]; if (!q) { q = new Type(*r); q->sg = t->sign == 1; } r = q; }
      break;
    case TypeSpec::Enum: r = enumType(t, s); if (!t->packed.empty()) r = typeDims(r, t->packed, s, true); break;
    case TypeSpec::Struct: r = structType(t, s); if (!t->packed.empty()) { if (!t->isPacked) err(t->loc, "packed dimension on an unpacked struct"); else r = typeDims(r, t->packed, s, true); } break;
    case TypeSpec::TypeOf: { if (Type* x = typeOfExprName(t->name, s, true)) r = x; else r = bind(t->name, s)->ty; break; }
    case TypeSpec::VIntf: {
      r = new Type; r->k = Type::VIf; r->w = 0; r->modport = t->modport; Atom n = t->name->name; if (t->name->k != EK::Ident) err(t->loc, "interface name expected"); auto mi = mods.find(n);
      if (mi == mods.end() || mi->second->kind != ModuleDecl::Interface) { err(t->loc, "'%s' is not an interface", n->c_str()); return tyChandle; } r->ifc = mi->second;
      if (t->name->params) { Scope* p = makeInst(r->ifc, n, nullptr, nullptr, t->loc, false); insts.pop_back(); p->connScope = s; fillInst(p, t->name->params, t->loc); r->ifScope = p; } break; }
    case TypeSpec::Interconnect: r = tyLogic; break;
    case TypeSpec::Named: {
      if (!t->name) { err(t->loc, "generic interface is only allowed as a port type"); return tyLogic; }
      r = typeOfExprName(t->name, s, false); if (!r) { throw CompileError{}; }
      if (t->modport && r->k == Type::VIf) { Type* q = new Type(*r); q->modport = t->modport; r = q; }
      if (!t->packed.empty()) { r = typeDims(r, t->packed, s, true); } break; }
  }
  typeCache[{t, s}] = r; return r;
}

Symbol* Elab::typeSymbol(Expr* e, Scope* s, bool quiet) {
  if (e->k == EK::Ident) {
    Symbol* y = find(s, e->name, false, e->loc, true); if (!y) { if (!quiet) err(e->loc, "unknown type '%s'", e->name->c_str()); return nullptr; } return y; }
  if (e->k == EK::Scope) return scopedLookup(e, s, quiet);
  if (!quiet) err(e->loc, "type name expected"); return nullptr;
}
// pkg::name, Class::name, Class#(..)::name
Symbol* Elab::scopedLookup(Expr* e, Scope* s, bool quiet, Scope** outScope) {
  Expr* l = e->a[0];
  if (l->k == EK::Ident && !l->params) {
    if (*l->name == "$unit") { Scope* cu = unitOf(s); Symbol* y = findIn(cu, e->name); if (y && ordered(y) && y->sc == cu && y->loc.seq > e->loc.seq) { if (!quiet) err(e->loc, "'%s' is used before its declaration (%s)", e->name->c_str(), locStr(y->loc).c_str()); return nullptr; } if (!y && !quiet) err(e->loc, "'%s' not found in $unit", e->name->c_str()); return y; }
    if (*l->name == "local") { if (!quiet) err(e->loc, "'local::' can only be used in the constraint block of randomize() with"); return nullptr; }   // 18.7.1. with 안의 것은 bindWithCons가 미리 바꿔 둔다
    Symbol* c = find(s, l->name, false, l->loc, true);
    if (c && c->k == Symbol::ClassS && !quiet) {   // 8.25.1: 매개변수가 있는 클래스를 이름만으로 쓰는 것은 그 클래스 안에서만 된다
      bool has = false, in = false; for (VarDecl* p : c->cdecl->params) has |= !p->isLocalParam; for (Scope* q = s; q; q = q->lex) in |= q->k == Scope::Class && q->cls->sym == c;
      if (has && !in) err(l->loc, "'%s' is a parameterized class and needs a specialization before '::' (write '%s#()' for the default one)", l->name->c_str(), l->name->c_str()); }
    if (!c || (c->k != Symbol::ClassS && c->k != Symbol::TypeS && c->k != Symbol::CoverG) || (c->k == Symbol::TypeS && pkgDecls.count(l->name) && (resolve(c), c->ty && c->ty->k != Type::Class))) {
      if (Scope* p = package(l->name, l->loc)) { Symbol* y = findIn(p, e->name); if (!y) { for (auto& st : p->stars) { (void)st; } auto x = p->exported.find(e->name); if (x != p->exported.end()) y = x->second; } if (!y && !quiet) err(e->loc, "'%s' not found in package '%s'", e->name->c_str(), l->name->c_str()); if (outScope) *outScope = p; return y; }
      if (!quiet) err(l->loc, "unknown package or class '%s'", l->name->c_str()); return nullptr; }
  }
  Type* t = typeOfExprName(l, s, quiet); if (!t) return nullptr;
  if (t->k == Type::CoverG) { return nullptr; }
  if (t->k != Type::Class) { if (!quiet) err(l->loc, "'%s' is not a class", l->name ? l->name->c_str() : "?"); return nullptr; }
  Symbol* y = findMember(t->cls, e->name); if (!y && !quiet) err(e->loc, "'%s' is not a member of class '%s'", e->name->c_str(), t->cls->name->c_str()); return y;
}
// 식이 타입을 가리키면 그 타입, 아니면 null
Type* Elab::typeOfExprName(Expr* e, Scope* s, bool quiet) {
  if (e->k == EK::TypeRef) return type(e->ty, s, true);
  if (e->k == EK::Index || e->k == EK::PartSel) {   // T[3:0] 는 식으로 파싱된다
    Type* b = typeOfExprName(e->a[0], s, true); if (!b) { if (!quiet) err(e->loc, "type expected"); return nullptr; }
    Dim d; if (!e->a[1]) { if (!quiet) err(e->loc, "type dimension expected"); return nullptr; } d.k = e->k == EK::Index ? Dim::Size : Dim::Range; d.l = e->a[1]; d.r = e->k == EK::PartSel ? e->a[2] : nullptr; return applyDim(b, d, s, b->bits() && d.k == Dim::Range);
  }
  if (e->k == EK::Member && !quiet) { BX* b = bind(e, s); if (b->op == BO::TypeR) return b->ty; err(e->loc, "type expected"); return nullptr; }
  if (e->k == EK::Member) { Expr* r = e; while (r->k == EK::Member || r->k == EK::Index) r = r->a[0]; if (r->k != EK::Ident) return nullptr; Symbol* y = find(s, r->name); if (!y || (y->k != Symbol::ScopeS && y->k != Symbol::ScopeArr)) return nullptr; Scope* c = y->scope; if (e->a[0]->k == EK::Ident && c) { Symbol* m = findIn(c, e->name); if (m && m->k == Symbol::TypeS) { resolve(m); return m->ty; } } return nullptr; }
  if (e->k != EK::Ident && e->k != EK::Scope) { if (!quiet) err(e->loc, "type expected"); return nullptr; }
  Symbol* y = typeSymbol(e, s, quiet); if (!y) return nullptr;
  switch (y->k) {
    case Symbol::TypeS: resolve(y); if (e->params && y->ty && y->ty->k == Type::Class) { err(e->loc, "'%s' cannot take parameters", e->name->c_str()); } return y->ty;
    case Symbol::NetType: resolve(y); return y->ty;
    case Symbol::ClassS: { ClassType* c = specialize(y, e->params, s, e->loc); return c ? c->ty : nullptr; }
    case Symbol::CoverG: return covergroupType(y);
    case Symbol::FwdType: if (!quiet) err(e->loc, "type '%s' is declared forward but never defined", y->name->c_str()); return nullptr;
    default: if (!quiet) { if (y->k == Symbol::Param && y->vd && y->vd->isTypeParam) { resolve(y); return y->ty; } err(e->loc, "'%s' is not a type", y->name->c_str()); } else if (y->k == Symbol::Param && y->vd && y->vd->isTypeParam) { resolve(y); return y->ty; } return nullptr;
  }
}

// ---------------------------------------------------------------- 이름 탐색
Symbol* Elab::findIn(Scope* s, Atom n) {
  auto it = s->syms.find(n); if (it != s->syms.end()) return it->second;
  if (s->k == Scope::Class) return findMember(s->cls, n);
  if (s->k == Scope::Unit) for (auto& i : s->stars) { auto x = i.pkg->syms.find(n); if (x != i.pkg->syms.end()) return x->second; }
  return nullptr;
}
Symbol* Elab::findMember(ClassType* c, Atom n) {
  for (ClassType* k = c; k; k = k->base) {
    if (k->layout == 0) layout(k);   // 속성의 자리(idx)는 배치할 때 정해진다. 찾기 전에 배치해야 밖에서 먼저 쓰인 특수화의 속성이 0번 자리를 가리키지 않는다
    auto it = k->scope->syms.find(n); if (it != k->scope->syms.end()) return it->second;
    for (ClassType* i : k->ifaces) if (Symbol* y = findMember(i, n)) if (y->k == Symbol::TypeS || y->k == Symbol::Param || y->k == Symbol::EnumC || k->decl->isInterface) return y;
  }
  return nullptr;
}
bool ordered(const Symbol* y) {   // 쓰기 전에 선언해야 하는 종류 (6.5). 함수, task, 인스턴스, 블록 이름은 뒤에서 선언해도 된다
  switch (y->k) { case Symbol::Var: case Symbol::Net: case Symbol::Param: case Symbol::Specparam: case Symbol::EnumC: case Symbol::TypeS: case Symbol::NetType: case Symbol::Local: case Symbol::ClassS: case Symbol::GateS: case Symbol::Genvar: case Symbol::Let: return true; default: return false; }
}
Symbol* Elab::quietFind(Scope* s, Atom n, SrcLoc at) { bool q = quietBind; quietBind = true; lateHit = false; Symbol* y = find(s, n, false, at); quietBind = q; return y; }
Symbol* Elab::find(Scope* s, Atom n, bool hier, SrcLoc at, bool wantType) {   // at이 있으면 그 뒤에 선언된 이름은 건너뛴다
  Symbol* late = nullptr;
  for (Scope* c = s; c; c = c->lex) {
    Symbol* own = findIn(c, n); if (own && at.seq && c->k != Scope::Class) {
      u32 q = own->loc.seq; bool imp = own->sc != c && own->sc && own->sc->k == Scope::Package; if (imp) { auto x = c->impSeq.find(n); q = x == c->impSeq.end() ? 0 : x->second; }
      if (q > at.seq && (imp || ordered(own))) { bool nv = own->k == Symbol::Var || own->k == Symbol::Net, pm = own->k == Symbol::Param || own->k == Symbol::Specparam || own->k == Symbol::EnumC; if (!wantType && !imp && ((nv && !opt.strictNV) || (pm && !opt.strictParam))) { if (!quietBind) warnAt(at, "'%s' is used before its declaration (%s)", n->c_str(), locStr(own->loc).c_str()); return own; } if (!late && !imp) late = own; } else return own; }
    else if (own) return own;
    Symbol* hit = nullptr;
    for (auto& i : c->stars) {
      if (at.seq && i.loc.seq > at.seq) continue;
      auto x = i.pkg->syms.find(n); Symbol* y = x != i.pkg->syms.end() ? x->second : nullptr; if (!y) { auto z = i.pkg->exported.find(n); if (z != i.pkg->exported.end()) y = z->second; }
      if (y && y != hit) { if (hit && !quietBind && hit->sc != y->sc) { err(s->loc, "'%s' is ambiguous: imported from both '%s' and '%s'", n->c_str(), hit->sc->name->c_str(), y->sc->name->c_str()); return hit; } hit = y; }
    }
    if (hit && own && !quietBind) err(own->loc, "'%s' is declared after it was used as an import from package '%s' (%s)", n->c_str(), hit->sc->name->c_str(), locStr(at).c_str());   // 26.3
    if (hit) return hit;
  }
  if (late && hier) if (Symbol* u = findUp(s, n)) if (u->k == Symbol::ScopeS || u->k == Symbol::ScopeArr) return u;
  if (late) { lateHit = true; if (!quietBind) err(at, "'%s' is used before its declaration (%s)", n->c_str(), locStr(late->loc).c_str()); return late; }
  return hier ? findUp(s, n) : nullptr;
}
bool sameRange(const Type* a, const Type* b) { while (a->k == Type::PArray && b->k == Type::PArray) { if (a->l != b->l || a->r != b->r) return false; a = a->el; b = b->el; } return a->k == Type::Int && b->k == Type::Int && a->w == 1 && b->w == 1 && !a->atom && !b->atom; }
void Elab::portRange(SrcLoc l, Atom n, TypeSpec* ps, const Type* pt, TypeSpec* bs, const Type* bt) {   // 방향 선언과 본문 선언의 범위는 같아야 한다 (23.2.2.1)
  bool scalar = ps->packed.empty(), vec = (bs->k == TypeSpec::Implicit || bs->k == TypeSpec::Builtin) && bt->bits() && !bt->atom;
  if (scalar ? !vec || bs->packed.empty() : sameRange(pt, bt)) return;
  if (scalar && !opt.ioRange) warnAt(l, "scalar port '%s' has a vector declaration", n->c_str()); else err(l, "port '%s' and its declaration have different ranges", n->c_str());
}
Symbol* Elab::findUp(Scope* s, Atom n) {   // 계층 이름의 첫 요소: 위쪽 인스턴스에서 찾는다
  static std::unordered_map<Scope*, Symbol*> self;
  auto me = [&](Scope* c) { Symbol*& y = self[c]; if (!y) { y = new Symbol; y->k = Symbol::ScopeS; y->name = c->name; y->scope = c; y->state = 2; } return y; };
  for (Scope* c = s; c; c = c->parent) {
    auto it = c->syms.find(n); if (it != c->syms.end()) return it->second;
    if (c->name == n || (c->mod && c->k != Scope::GenBlk && c->k != Scope::Block && c->k != Scope::Func && c->k != Scope::Class && c->k != Scope::ClockingB && c->mod->name == n)) return me(c);
  }
  for (Scope* t : tops) if (t->name == n) return me(t);
  auto p = pkgs.find(n); if (p != pkgs.end()) return me(p->second);
  return nullptr;
}

// ---------------------------------------------------------------- 심볼 해석
void Elab::resolve(Symbol* y) {
  if (y->state == 2) return;
  if (y->state == 1) { if (y->k == Symbol::Var && y->ty) return; err(y->loc, "circular definition of '%s'", y->name->c_str()); throw CompileError{}; }
  y->state = 1; vector<BX*> saveD; saveD.swap(dollar); struct Keep { bool &v, o; ~Keep() { v = o; } } keep{noSpec, noSpec}; noSpec = y->k == Symbol::Param && y->vd && !y->vd->isSpec;
  switch (y->k) {
    case Symbol::Param: case Symbol::Specparam: {
      VarDecl* v = y->vd;
      if (v->isTypeParam) {
        if (y->hasOvr && y->ovrTy) y->ty = y->ovrTy; else if (y->hasOvr && y->ovrE) { y->ty = typeOfExprName(y->ovrE, y->ovrSc, false); if (!y->ty) y->ty = tyLogic; } else if (v->typeInit) y->ty = type(v->typeInit, y->sc, true); else { err(y->loc, "type parameter '%s' has no value", y->name->c_str()); y->ty = tyLogic; }
        if (v->restrict_ != T::Eof) { const Type* q = y->ty; bool st = q->k == Type::Struct || q->k == Type::PStruct, ok = v->restrict_ == T::kw_enum ? q->k == Type::Enum : v->restrict_ == T::kw_struct ? st && !q->isUnion : v->restrict_ == T::kw_union ? st && q->isUnion : q->k == Type::Class; if (!ok) err(y->hasOvr && y->ovrE ? y->ovrE->loc : y->loc, "type parameter '%s' needs a %s type but got %s", y->name->c_str(), tokName(v->restrict_), tyName(q).c_str()); }
        break; }
      Type* t = nullptr; bool implicitSign = false;
      if (v->type && (v->type->k != TypeSpec::Implicit || !v->type->packed.empty())) t = type(v->type, y->sc); else if (v->type && v->type->sign) implicitSign = true;
      if (t && !v->dims.empty()) t = typeDims(t, v->dims, y->sc, false);
      BX* b = nullptr;
      if (y->hasOvr && y->ovrE) {
        constOnly++; b = bind(y->ovrE, y->ovrSc, t); constOnly--;
        if (b->op == BO::Null && t && t->handle()) { y->ty = t; y->val = Value::mkObj(nullptr); break; }
        if (b->op == BO::Dollar) { b = mkConst(Value::mkInt(32, 0x7fffffff), tyInteger, y->loc); y->isConst = true; }
        if (b->op == BO::TypeR) { err(y->ovrE->loc, "parameter '%s' needs a value, not a type", y->name->c_str()); b = mkConst(Value::mkInt(32, 0), tyInteger, y->loc); }
      } else if (y->hasOvr) { if (y->ovr.k == VK::None) { err(y->loc, "invalid override for parameter '%s'", y->name->c_str()); y->ty = t ? t : tyInt; y->val = defVal(y->ty); break; } b = mkConst(y->ovr, y->ovrTy ? y->ovrTy : tyInteger, y->loc); b->unsized = y->ovrUnsized; }
      else if (v->init) {
        constOnly++; b = bind(v->init, y->sc, t); constOnly--;
        if (b->op == BO::Null && t && t->handle()) { y->ty = t; y->val = Value::mkObj(nullptr); break; }
        if (b->op == BO::Dollar) { b = mkConst(Value::mkInt(32, 0x7fffffff), tyInteger, y->loc); y->isConst = true; }
        if (b->op == BO::TypeR) { err(y->loc, "parameter '%s' needs a value, not a type", y->name->c_str()); b = mkConst(Value::mkInt(32, 0), tyInteger, y->loc); } }
      else { err(y->loc, "parameter '%s' has no value", y->name->c_str()); b = mkConst(Value::mkInt(32, 0), tyInteger, y->loc); }
      if (t) { y->ty = t; b = assignConv(b, t, y->loc, "parameter"); if (t->isReal() && b->ty->bits()) b = conv(b, t, y->loc); }
      else { y->ty = b->ty; if (implicitSign && b->ty->bits()) { y->ty = tyBits(b->ty->w, v->type->sign == 1, b->ty->four); b = conv(b, y->ty, y->loc); } y->unsizedParam = b->unsized; if (b->unsized && b->ty->bits() && !b->ty->four) y->ty = b->ty->w == 32 && b->ty->sg ? tyInteger : tyBits(b->ty->w, b->ty->sg, true); if (b->op == BO::Const && b->name && b->ty->bits()) y->strLit = b->name; }   // 크기 없는 수의 파라미터는 4-state라 범위 밖 비트가 x다
      y->val = evalConst(b); if (y->val.k == VK::None) { if (!diag.errors) err(y->loc, "value of parameter '%s' is not constant", y->name->c_str()); y->val = defVal(y->ty); }
      break; }
    case Symbol::Var: case Symbol::Net: {
      VarDecl* v = y->vd; Type* t = v ? type(v->type, y->sc) : tyLogic;
      if (v && y->vd2) { Type *t1 = t, *t2 = type(y->vd2->type, y->sc); portRange(y->loc, y->name, v->type, t1, y->vd2->type, t2); t = t2; if (v->type->sign == 1 && t->bits() && !t->sg && t->k != Type::Enum && t->k != Type::PStruct) { t = new Type(*t); t->sg = true; } }
      if (v) { t = typeDims(t, v->dims.empty() && y->vd2 ? y->vd2->dims : v->dims, y->sc, false); }
      y->ty = t; Signal* g = new Signal; g->ty = t; g->sym = y; y->sig = g; bool net = y->k == Symbol::Net;
      if (net && !(t->bits() || t->k == Type::Fixed || t->k == Type::Struct || t->isReal())) { err(y->loc, "net '%s' cannot have type %s", y->name->c_str(), tyName(t).c_str()); }
      if (net) { g->flags |= SF_NET; g->netKind = v ? (y->vd2 && y->vd2->net != T::Eof ? y->vd2->net : v->net) : T::kw_wire; if (g->netKind == T::Eof) g->netKind = T::kw_wire; g->v = defValZ(t); netSigs.push_back(g); } else g->v = defVal(t);
      break; }
    case Symbol::Local: y->ty = typeDims(type(y->vd->type, y->sc), y->vd->dims, y->sc, false); break;
    case Symbol::Prop: y->ty = typeDims(type(y->vd->type, y->sc), y->vd->dims, y->sc, false); if (y->isStatic && !y->sig) { Signal* g = new Signal; g->ty = y->ty; g->sym = y; g->v = defVal(y->ty); y->sig = g; if (y->vd->init) { struct K { bool &r, o; ~K() { r = o; } } k{noThis, noThis}; if (running) noThis = true; if (running) { Value v; y->state = 2; lower(assignConv(bind(y->vd->init, y->sc, y->ty), y->ty, y->loc))->evv(nullptr, v); g->v = v; } else inits.push_back({y, y->sc}); } } break;
    case Symbol::TypeS: y->ty = type(y->ts, y->sc); if (y->dims && !y->dims->empty()) y->ty = typeDims(y->ty, *y->dims, y->sc, false);
      if (!y->ty->name && (y->ty->k == Type::Enum || y->ty->k == Type::Struct || y->ty->k == Type::PStruct) && (!y->dims || y->dims->empty())) y->ty->name = y->name; break;
    case Symbol::NetType: y->ty = type(y->ts, y->sc); break;
    case Symbol::EnumC: { Type* t = type(y->ts, y->sc); while (t->k == Type::PArray) t = t->el; y->ty = t; bool ok = false; for (auto& m : t->en) if (m.name == y->name) { y->val = m.v; ok = true; } if (!ok) y->val = Value::mkInt(t->w, 0); break; }
    case Symbol::Func: sig(y->fn); break;
    default: break;
  }
  if (y->k == Symbol::Var && y->ty->k == Type::VIf && y->sc && (y->sc->k == Scope::Interface || (y->isPort && y->sc->k == Scope::Module))) err(y->loc, "a virtual interface cannot be %s", y->isPort ? "a port" : "an interface item");   // 25.9
  if (y->k == Symbol::Net && !opt.xtypes && !(y->ty->bits() && y->ty->four) && !y->ty->aggr()) err(y->loc, "net '%s' needs a 4-state type", y->name->c_str());
  y->state = 2; saveD.swap(dollar);
}
