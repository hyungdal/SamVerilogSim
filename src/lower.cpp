// BX -> 실행 노드(Ex, Lx), 감도 목록 계산
#include "elab.h"
#include "nodes.h"
#include <cmath>

Loc* gLhs = nullptr;
static int tyDepth(const Type* t) { if (t->k == Type::Fixed) return 1 + tyDepth(t->el); if (t->k == Type::Struct) { int d = 0; for (auto& f : t->f) d = std::max(d, tyDepth(f.ty)); return d + 1; } return t->aggr() ? 100 : 0; }
Value* subValue(Signal* s, u32 leaf, const Type* want) {   // 신호 안에서 want 타입인 부분을 찾는다
  Value* v = &s->v; const Type* t = s->ty; int wd = want ? tyDepth(want) : 0;
  while ((t->k == Type::Fixed || t->k == Type::Struct) && v->k == VK::Agg) {
    if (want && want->aggr() && tyDepth(t) <= wd) break;
    if (t->k == Type::Fixed) { u32 n = t->el->leaves; v = &v->g->v[leaf / n]; leaf %= n; t = t->el; }
    else { size_t i = 0; while (i + 1 < t->f.size() && t->f[i + 1].off <= leaf) i++; leaf -= t->f[i].off; v = &v->g->v[i]; t = t->f[i].ty; } }
  return v;
}
void rootSig(Signal*& s, u32& leaf, i64& lsb, bool& part) { while (s->alias) { leaf += s->aLeaf; if (s->aPart) { lsb += s->aLsb; part = true; } s = s->alias; } }

bool IdxEv::get(Frame* f, i64& o) const {   // x나 z가 있으면 false. 너무 큰 값은 뒤의 계산이 넘치지 않게 자른다
  static constexpr i64 BIG = 1ll << 36;
  if (w <= 64) { V2 v = e->ev(f); if (v.b) return false; o = sg ? sext(v.a, w) : v.a >> 63 ? BIG : (i64)v.a; o = std::clamp(o, -BIG, BIG); return true; }
  u64* t = WTMP(w); e->evw(f, t); if (wv::hasX(t, w)) return false; u32 n = nW(w); bool neg = sg && (t[(w - 1) / 64] >> ((w - 1) % 64) & 1); u64 fill = neg ? ~0ull : 0; bool big = ((i64)t[0] < 0) != neg; for (u32 i = 1; i < n; i++) if (t[i] != (i == n - 1 ? fill & topMask(w) : fill)) big = true; o = big ? (neg ? -BIG : BIG) : std::clamp((i64)t[0], -BIG, BIG); return true;
}
IdxEv Elab::idxEv(BX* b) { IdxEv i; i.e = lower(b); i.sg = b->ty->sg; i.w = b->ty->w; return i; }
AKey mkKey(const Value& v, const Type* kt) { AKey k; bool sg = kt && kt->sg; if (v.k == VK::Str) { k.isStr = true; k.s = v.str(); return k; } if (v.k == VK::Obj) { k.v = (u64)v.o; return k; } if (v.k == VK::Real) { memcpy(&k.v, &v.r, 8); return k; } if (v.w > 64) { k.isStr = true; const u64* w = v.words(); for (int i = nW(v.w) - 1; i >= 0; i--) for (int j = 7; j >= 0; j--) k.s += (char)(w[i] >> (j * 8)); return k; } k.v = sg ? (u64)sext(v.a, kt->w <= 64 ? kt->w : v.w) ^ (1ull << 63) : v.a; return k; }   // 부호 있는 키도 순서가 맞게. 값은 키 형으로 바뀌어 오지만(assocKey) 0으로 늘린 값은 v.w가 좁은 채라서 키 형의 폭으로 본다
Value keyVal(const AKey& k, const Type* t) {
  if (t && t->k == Type::Str) return Value::mkStr(k.s); if (t && t->handle()) return Value::mkObj((Obj*)k.v); if (t && t->isReal()) { double d; memcpy(&d, &k.v, 8); return Value::mkReal(d); }
  u32 w = t ? t->w : 32; if (w > 64) { vector<u64> v(nW(w) * 2); size_t p = 0; for (int i = nW(w) - 1; i >= 0; i--) for (int j = 7; j >= 0; j--) v[i] |= (u64)(u8)k.s[p++] << (j * 8); return Value::mkWide(w, v.data()); }
  return Value::mkInt(w, t && t->sg ? k.v ^ (1ull << 63) : k.v);
}

// ---------------------------------------------------------------- 비트열 변환
void packBits(const Value& v, const Type* t, Bits& o) {
  if (t->bits()) { for (u32 i = t->w; i-- > 0;) { V2 b = wv::bit(v.words(), v.w, i); o.push_back(b.b ? (b.a ? 3 : 2) : b.a); } return; }
  if (t->k == Type::Str) { for (char c : v.str()) for (int i = 7; i >= 0; i--) o.push_back((u8)c >> i & 1); return; }
  if (t->isReal()) { u64 x; memcpy(&x, &v.r, 8); for (int i = 63; i >= 0; i--) o.push_back(x >> i & 1); return; }
  if (v.k != VK::Agg) return; Agg* g = v.g;
  if (t->k == Type::Struct && t->isUnion) { Value v; unionRead(g, 0, v); packBits(v, t->f[0].ty, o); return; }   // union은 첫 멤버로 편다 (11.4.14.1)
  if (t->k == Type::Struct) { for (size_t i = 0; i < t->f.size(); i++) packBits(g->v[i], t->f[i].ty, o); return; }
  if (g->k == Agg::Assoc) { for (auto& kv : *g->m) packBits(kv.second, t->el, o); return; }
  for (size_t i = 0; i < g->size(); i++) packBits(g->at(i), t->el, o);
}
static size_t bitLen(const Type* t) { if (t->bits()) return t->w; if (t->k == Type::Fixed) return bitLen(t->el) * t->count(); if (t->k == Type::Struct && t->isUnion) return bitLen(t->f[0].ty); if (t->k == Type::Struct) { size_t n = 0; for (auto& f : t->f) n += bitLen(f.ty); return n; } return 0; }
void unpackBits(const Bits& b, size_t& pos, const Type* t, Value& o, bool rest) {
  if (t->bits()) { vector<u64> w(nW(t->w) * 2); for (u32 i = 0; i < t->w; i++) { u8 x = pos < b.size() ? b[pos] : 0; pos++; if (x) wv::setBit(w.data(), t->w, t->w - 1 - i, x & 1, t->four ? x >> 1 : 0); if (!t->four && x > 1) wv::setBit(w.data(), t->w, t->w - 1 - i, 0, 0); } o = Value::mkWide(t->w, w.data()); return; }
  if (t->k == Type::Str) { string s; while (pos + 8 <= b.size()) { int c = 0; for (int i = 0; i < 8; i++) c = c << 1 | (b[pos++] & 1); s += (char)c; } o = Value::mkStr(s); return; }
  if (t->k == Type::Fixed) { Agg* g = new Agg(Agg::Fixed); u32 n = t->count(); g->v.resize(n); for (u32 i = 0; i < n; i++) unpackBits(b, pos, t->el, g->v[i], false); o = Value::mkAgg(g); return; }
  if (t->k == Type::Struct && t->isUnion) { Value v; unpackBits(b, pos, t->f[0].ty, v, rest); o = unionVal(t, 0, std::move(v)); return; }
  if (t->k == Type::Struct) { Agg* g = new Agg(Agg::Struct); g->v.resize(t->f.size()); for (size_t i = 0; i < t->f.size(); i++) unpackBits(b, pos, t->f[i].ty, g->v[i], false); o = Value::mkAgg(g); return; }
  if (t->k == Type::Dyn || t->k == Type::Queue) { Agg* g = new Agg(t->k == Type::Dyn ? Agg::Dyn : Agg::Queue); size_t n = bitLen(t->el); while (rest && pos < b.size()) { size_t p0 = pos; g->v.emplace_back(); unpackBits(b, pos, t->el, g->v.back(), t->el->aggr() && !n); if (pos == p0) break; } o = Value::mkAgg(g); return; }
  o = defVal(t);
}
void bitsToWords(const Bits& b, u32 w, u64* d) {   // 왼쪽 정렬, 모자라면 0
  wv::zero(d, w); for (u32 i = 0; i < w && i < b.size(); i++) if (b[i]) wv::setBit(d, w, w - 1 - i, b[i] & 1, b[i] >> 1);
}

// ---------------------------------------------------------------- 폭 맞추기
Ex* Elab::extend(Ex* e, u32 from, u32 to, bool sg) {
  if (from == to) return e;
  if (to < from) { if (from <= 64) { Ex* r = new MaskEx(e, maskW(to)); r->w = to; r->two = e->two; return r; } Ex* r = new TruncEx(e, from); r->w = to; r->two = e->two; return r; }
  if (to <= 64) { if (!sg && e->ownW) { Ex* r = new MaskEx(e, maskW(from)); r->w = to; r->two = e->two; return r; } if (!sg) { e->w = to; return e; } Ex* r = new SExtEx(e, from, to); r->w = to; r->two = e->two; return r; }
  Ex* r = new WExtEx(e, from, sg); r->w = to; r->two = e->two; return r;
}
static Ex* constEx(const Value& v) { Ex* e; if (v.k == VK::Int) { if (v.w <= 64) e = new ConstEx({v.a, v.b}); else e = new ConstValEx(v); e->w = v.w; e->two = !v.hasX(); } else if (v.k == VK::Real) e = new RConstEx(v.r); else e = new ConstValEx(v); return e; }
static T logical(T t) { return t; }

Ex* Elab::lower(BX* b) {
  if (b->ty->bits()) return lowerCtx(b, b->ty->w, b->ty->sg);
  if (b->isConst) return constEx(b->cv);
  return lowerV(b);
}
Ex* Elab::lowerBool(BX* b) {
  if (b->isConst) { bool x = b->cv.k == VK::Int && !b->cv.isTrue() && b->cv.hasX(); Ex* e = new ConstEx(x ? V2{1, 1} : V2{b->cv.isTrue(), 0}); e->w = 1; e->two = !x; return e; }
  if (b->ty->bits()) { Ex* e = lower(b); if (b->ty->w == 1) return e; Ex* r = b->ty->w <= 64 ? (Ex*)new RedOr64(e) : (Ex*)new RedWEx(T::Or, e, b->ty->w); r->w = 1; r->two = e->two; return r; }
  if (b->ty->isReal()) { Ex* r = new RCmpEx(T::NotEq, lowerV(b), new RConstEx(0)); r->w = 1; r->two = true; return r; }
  Ex* r = new ObjEqEx(lowerV(b), constEx(Value::mkObj(nullptr)), true); r->w = 1; r->two = true; return r;
}
Ex* Elab::lowerCtx(BX* b, u32 W, bool S) {
  if (b->op == BO::Unbased) { Value v; if (b->n == 1) { v = Value::mkInt(W, 0); u64* q = v.words(); for (u32 i = 0; i < nW(W); i++) q[i] = ~0ull; q[nW(W) - 1] &= topMask(W); } else v = b->n == 0 ? Value::mkInt(W, 0) : b->n == 2 ? Value::mkZ(W) : Value::mkX(W); return constEx(v); }
  u32 w = b->ty->w;
  bool redo = b->isConst && b->ty->sg && !S && (b->op == BO::Bin || b->op == BO::Un || b->op == BO::Cond);   // 부호 없는 문맥에서는 접어 둔 값이 다를 수 있다
  if (b->op == BO::Const || (b->isConst && W == w && !redo)) {
    if (W == w) return constEx(b->cv);
    u64* t = WTMP(W); wv::resize(t, W, b->cv.words(), b->cv.w, S && b->ty->sg); if (b->unsized && b->isLit) { V2 top = wv::bit(b->cv.words(), w, w - 1); if (top.b) for (u32 i = w; i < W; i++) wv::setBit(t, W, i, top.a, 1); } return constEx(Value::mkWide(W, t)); }
  if (b->isConst && b->op != BO::Bin && b->op != BO::Un && b->op != BO::Cond) { u64* t = WTMP(W); wv::resize(t, W, b->cv.words(), b->cv.w, S && b->ty->sg); return constEx(Value::mkWide(W, t)); }
  auto fin = [&](Ex* e) -> Ex* { e->w = W; if (b->isConst) { Value v; e->evv(nullptr, v); return constEx(v); } return e; };
  if (b->op == BO::Bin && b->k[0]->ty->bits() && b->k[1]->ty->bits()) {
    T op = b->t; BX *l = b->k[0], *r = b->k[1];
    switch (op) {
      case T::Plus: case T::Minus: case T::Star: case T::Slash: case T::Percent: case T::And: case T::Or: case T::Xor: case T::Xnor: {
        Ex *x = lowerCtx(l, W, S), *y = lowerCtx(r, W, S); Ex* e; bool two = x->two && y->two;
        if (W <= 64) e = mkBin64(op, x, y, W, S); else e = new WBinEx(op, x, y, S); e->two = two && op != T::Slash && op != T::Percent; return fin(e); }
      case T::Shl: case T::Shr: case T::AShl: case T::AShr: { Ex *x = lowerCtx(l, W, S), *y = lower(r); Ex* e = W <= 64 && r->ty->w <= 64 ? (Ex*)new Shift64(op, x, y, W, S) : (Ex*)new WShiftEx(op, x, y, r->ty->w, S); e->two = x->two && y->two; return fin(e); }
      case T::StarStar: { Ex *x = lowerCtx(l, W, S), *y = lower(r); Ex* e = new PowEx(x, y, S && l->ty->sg, r->ty->w, r->ty->sg); e->w = W; return fin(e); }
      default: break; } }
  if (b->op == BO::Un && b->k[0]->ty->bits() && (b->t == T::Plus || b->t == T::Minus || b->t == T::Tilde)) { Ex* x = lowerCtx(b->k[0], W, S); if (b->t == T::Plus) return x; Ex* e = W <= 64 ? (b->t == T::Minus ? (Ex*)new Neg64(x, maskW(W)) : (Ex*)new Not64(x, maskW(W))) : (Ex*)new WUnEx(b->t, x); e->two = x->two; return fin(e); }
  if (b->op == BO::Cond && b->k[1]->ty->bits() && b->k[2]->ty->bits()) { Ex *c = lowerBool(b->k[0]), *x = lowerCtx(b->k[1], W, S), *y = lowerCtx(b->k[2], W, S); Ex* e = W <= 64 ? (Ex*)new Cond64(c, x, y, maskW(W)) : (Ex*)new WCondEx(c, x, y); e->two = c->two && x->two && y->two; return fin(e); }
  Ex* e = lowerSelf(b); if (!e->w) e->w = w; if (!b->ty->four) e->two = true; return extend(e, w, W, S && b->ty->sg);
}
int Elab::depthOf(Symbol* y) { int d = 0; for (FrameInfo* f = curFi; f; f = f->up, d++) if (f == y->fi) return d; err(y->loc, "automatic variable '%s' is not accessible here", y->name->c_str()); throw CompileError{}; }
Ex* Elab::sigEx(Signal* s, u32 leaf, Type* t) {
  i64 lsb = 0; bool part = false; rootSig(s, leaf, lsb, part);
  if (part) { Value* p = subValue(s, leaf, nullptr); Ex* e = new PtrEx(p); e->w = p->w; Ex* r = p->w <= 64 ? (Ex*)new SelC64(e, (u32)lsb, maskW(t->w)) : (Ex*)new SelEx(e, p->w, IdxEv{}, lsb, 0, t->w, false); r->w = t->w; return r; }
  Value* p = subValue(s, leaf, t); if (t->isReal()) return new RPtrEx(p); Ex* e = t->bits() && t->w <= 64 ? (Ex*)new PtrEx(p) : (Ex*)new PtrVEx(p); e->w = t->w; return e;
}
// 자기 폭으로 계산되는 정수 식
Ex* Elab::lowerSelf(BX* b) {
  Type* t = b->ty; u32 w = t->w;
  switch (b->op) {
    case BO::Sig: return sigEx(b->sig, (u32)b->n, t);
    case BO::Bin: {
      T op = logical(b->t); BX *l = b->k[0], *r = b->k[1]; Ex* e = nullptr;
      if (op == T::AndAnd || op == T::OrOr || op == T::Arrow || op == T::Equiv || op == T::AndAndAnd) { e = new LogEx(op, lowerBool(l), lowerBool(r)); e->w = 1; return e; }
      if (l->ty->isReal() || r->ty->isReal()) { e = new RCmpEx(op, lower(l), lower(r)); e->w = 1; return e; }
      if (l->ty->k == Type::Str) { e = new StrCmpEx(op, lower(l), lower(r)); e->w = 1; return e; }
      if (l->ty->handle()) { e = new ObjEqEx(lower(l), lower(r), op == T::NotEq || op == T::CaseNe); e->w = 1; return e; }
      if (l->ty->aggr()) { e = new AggEqEx(op, lower(l), lower(r)); e->w = 1; return e; }
      u32 cw = std::max(l->ty->w, r->ty->w); bool cs = l->ty->sg && r->ty->sg; Ex *x = lowerCtx(l, cw, cs), *y = lowerCtx(r, cw, cs);
      e = cw <= 64 ? mkCmp64(op, x, y, cw, cs) : new WCmpEx(op, x, y, cw, cs); e->w = 1; e->two = (x->two && y->two) || op == T::CaseEq || op == T::CaseNe; return e; }
    case BO::Un: {
      Ex* e; BX* k = b->k[0]; if (b->t == T::Not) { Ex* x = lowerBool(k); e = new LNotEx(x); e->two = x->two; e->w = 1; return e; }
      Ex* x = lower(k); u32 kw = k->ty->w; e = kw <= 64 ? mkRed64(b->t, x, maskW(kw)) : new RedWEx(b->t, x, kw); e->w = 1; e->two = x->two; return e; }
    case BO::Sel: {
      BX* a = b->k[0]; u32 aw = a->ty->w; Ex* x = lower(a); Ex* e; bool two = !t->four;
      if (b->k.size() == 1) { if (b->n >= 0 && b->n + b->sw <= aw && aw <= 64) { e = new SelC64(x, (u32)b->n, maskW(b->sw)); e->two = x->two; } else { e = new SelEx(x, aw, IdxEv{}, b->n, 0, b->sw, two); e->two = x->two && b->n >= 0 && b->n + b->sw <= aw; } }
      else { IdxEv i = idxEv(b->k[1]); if (aw <= 64) e = new SelD64(x, aw, i, b->n, b->n2, b->sw, two); else e = new SelEx(x, aw, i, b->n, b->n2, b->sw, two); e->two = two; }
      e->w = b->sw; return b->k.size() == 1 && b->n2 ? tagCheck(b, e) : e; }
    case BO::Concat: {
      if (b->k.size() == 1) return lower(b->k[0]);
      if (b->flag2) { auto* c = new WConcatEx; u32 off = w; for (BX* k : b->k) { if (k->op == BO::Repl && !k->n) { Ex* x = lower(k->k[0]); if (!x->w) x->w = k->k[0]->ty->w; c->k.push_back({new DropEx(x), off ? off - 1 : 0, 1}); continue; } off -= k->ty->w; c->k.push_back({lower(k), off, k->ty->w}); } c->w = w; if (w > 64) return c; Ex* r = new SelEx(c, w, IdxEv{}, 0, 0, w, false); r->w = w; return r; }
      if (w <= 64) { auto* c = new Concat64; u32 off = w; bool two = true; for (BX* k : b->k) { off -= k->ty->w; Ex* x = lower(k); two &= x->two; c->k.push_back({x, off}); } c->w = w; c->two = two; if (c->k.size() == 2) { Ex* q = new Concat2(c->k[0].e, c->k[1].e, c->k[0].sh); q->w = w; q->two = two; return q; } return c; }
      auto* c = new WConcatEx; u32 off = w; bool two = true; for (BX* k : b->k) { off -= k->ty->w; Ex* x = lower(k); two &= x->two; c->k.push_back({x, off, k->ty->w}); } c->w = w; c->two = two; return c; }
    case BO::Repl: { Ex* x = lower(b->k[0]); u32 kw = b->k[0]->ty->w; if (w <= 64) { auto* c = new Repl64(x, kw, (u32)b->n); c->w = w; c->two = x->two; return c; } auto* c = new WConcatEx; c->rep = (u32)b->n; c->k.push_back({x, 0, kw}); c->w = w; c->two = x->two; return c; }
    case BO::Conv: { if (t->k == Type::Untyped) return mkBox(lower(b->k[0]), b->k[0]->ty);
      BX* a = b->k[0]; Type* f = a->ty; Ex* e;
      if (a->op == BO::Stream) { e = new BitsToInt(lowerV(a), a->ty); e->w = w; }
      else if (f->bits()) { if (b->flag) { e = extend(lower(a), f->w, w, f->sg); } else { u32 W = std::max(w, f->w); e = extend(lowerCtx(a, W, f->sg), W, w, false); } }
      else if (f->isReal()) { e = new RToIEx(lower(a)); e->w = w; }
      else if (f->k == Type::Str) { e = new StrToIEx(lower(a)); e->w = w; }
      else if (f->aggr()) { e = new BitsToInt(lower(a), f, true); e->w = w; }
      else { err(b->loc, "unsupported conversion from %s to %s", tyName(f).c_str(), tyName(t).c_str()); throw CompileError{}; }
      if (!t->four && !e->two) { Ex* r = w <= 64 ? (Ex*)new To2Ex(e) : (Ex*)new WTo2Ex(e); r->w = w; r->two = true; return r; } return e; }
    case BO::Inside: {
      if (b->flag) { Ex* e = new InArrEx(lower(b->k[0]), lower(b->k[1])); e->w = 1; return e; }
      auto* e = new OrListEx; for (size_t i = 1; i < b->k.size(); i++) e->k.push_back(lowerBool(b->k[i])); e->w = 1; return e; }
    case BO::Stream: return lowerV(b);
    case BO::StrIdx: { Ex* e = new StrIdxEx(lower(b->k[0]), idxEv(b->k[1])); e->w = 8; e->two = true; return e; }
    default: { Ex* e = lowerV(b); e->w = w; return e; }
  }
}
Ex* Elab::lowerCall(BX* b) {
  auto* c = new CallEx; c->fn = b->fn; c->loc = b->loc; size_t i = 0; if (b->flag) c->self = lower(b->k[i++]); c->virt = b->flag && !b->flag2 && !b->aux && b->fn->isVirtual; if (b->aux) c->vifName = b->fn->name; sig(b->fn);
  if (!b->aux && b->fn->cls == nullptr) c->self = nullptr; static const u32 stdF = fileId("<std>"); c->nn = b->fn->cls && !b->fn->isStatic && b->fn->decl->loc.file == stdF;
  for (size_t j = 0; j < b->fn->args.size(); j++, i++) { ArgInfo& a = b->fn->args[j]; BX* v = b->k[i]; CallArg x; x.dir = a.dir; x.ty = a.ty; x.slot = (u32)j; x.sig = a.sym ? a.sym->sig : nullptr; x.aty = v->ty;
    if (a.dir == ast::Dir::In || a.dir == ast::Dir::None) x.in = lower(v);
    else if (a.dir == ast::Dir::Ref || a.dir == ast::Dir::ConstRef) { if (isLv(v) && (v->ty == a.ty || !v->ty->bits() || tyEquiv(v->ty, a.ty) || true)) { if (isLv(v)) x.out = lowerL(v); } else x.in = lower(v); }
    else { x.targets = outTargets(v, a.ty, x.outConv); if (a.dir == ast::Dir::InOut) x.in = lower(v->ty == a.ty ? v : assignConv(v, a.ty, v->loc)); }
    c->args.push_back(x); }
  if (b->fn->args.size() > 1) for (auto& x : c->args) if (x.sig && x.in) { std::function<bool(BX*)> calls = [&](BX* q) { if (!q) return false; if (q->op == BO::Call) return true; for (BX* k : q->k) if (calls(k)) return true; return false; }; for (BX* k : b->k) c->nest |= calls(k); break; }
  c->ret = b->fn->ret; return c;
}
// 출력 인자: 형식 타입의 값을 실제 인자로 옮기는 대입
vector<OutT>* Elab::outTargets(BX* v, Type* formal, Ex*& cv) {
  auto* o = new vector<OutT>; auto* h = new HoldEx; h->w = formal->w; BX* d = mk(BO::LhsVal, formal, v->loc); d->aux = h; BX* c = formal == v->ty ? d : (v->ty->k == Type::Enum && formal->bits()) ? conv(d, v->ty, v->loc, true) : assignConv(d, v->ty, v->loc); cv = lower(c); o->push_back({nullptr, 0, 0, h});
  std::function<void(BX*, u32)> go = [&](BX* x, u32 off) { if (x->op == BO::StrIdx) { auto* q = new HoldEx; q->w = 8; q->v = Value::mkInt(8, 0); BX* s = mk(BO::LhsVal, tyByte, x->loc); s->aux = q; BX* m = mk(BO::Method, tyVoid, x->loc, {x->k[0], x->k[1], s}); m->name = intern("putc"); o->push_back({nullptr, off, 8, q, lower(m)}); return; }
    if (x->op == BO::Concat) { u32 p = off + x->ty->w; for (BX* k : x->k) { p -= k->ty->w; go(k, p); } return; } if (x->op == BO::Slice || x->op == BO::Agg || x->op == BO::Stream || x->op == BO::StrIdx || x->op == BO::Clk) { err(x->loc, "unsupported output argument"); throw CompileError{}; } o->push_back({lowerL(x), off, x->ty->w, nullptr, nullptr, v->ty->four && !x->ty->four}); };
  go(v, 0); return o;
}
Ex* Elab::lowerV(BX* b) {   // 정수 외의 종류, 또는 공통 접근 노드
  Type* t = b->ty; if (b->isConst && b->op != BO::Unbased) return constEx(b->cv);
  auto W = [&](Ex* e) { e->w = t->w; return e; };
  switch (b->op) {
    case BO::Sig: return sigEx(b->sig, (u32)b->n, t);
    case BO::Local: { int d = depthOf(b->sym); if (b->sym->isRef) return W(new RefEx(d, b->sym->slot, t->isReal())); if (t->bits() && t->w <= 64) return W(d == 0 ? (Ex*)new Loc0Ex(b->sym->slot) : (Ex*)new LocNEx(d, b->sym->slot)); return W(new LocalVEx(d, b->sym->slot)); }
    case BO::This: return new ThisEx;
    case BO::Prop: return W(new PropEx(lower(b->k[0]), (u32)b->n, b->loc));
    case BO::VifSig: return W(new VifEx(lower(b->k[0]), b->name, b->loc, t->k == Type::VIf));
    case BO::Elem: {
      BX* a = b->k[0]; Type* at = a->ty; Ex* x = lower(a); Value dv = !t->four && t->bits() ? Value::mkInt(t->w, 0) : defVal(t); if (at->k == Type::Assoc) return W(new AssocEx(x, lower(b->k[1]), dv, at));
      ElemEx* e = new ElemEx(x, idxEv(b->k[1]), at, dv); e->chk = oobMark; return W(e); }
    case BO::Field: return W(b->k[0]->ty->isUnion && !b->flag ? unionField(b) : new FieldEx(lower(b->k[0]), (u32)b->n));
    case BO::TaggedE: case BO::Match: return W(lowerMatch(b));
    case BO::Null: return constEx(Value::mkObj(nullptr));
    case BO::Conv: { if (t->k == Type::Untyped) return mkBox(lower(b->k[0]), b->k[0]->ty);
      BX* a = b->k[0]; Type* f = a->ty;
      if (t->isReal()) { if (f->isReal()) return t->k == Type::ShortReal ? (Ex*)new ToFloatEx(lower(a)) : lower(a); if (f->bits()) { Ex* e = new IToREx(lower(a), f->w, f->sg); return t->k == Type::ShortReal ? new ToFloatEx(e) : e; } if (f->k == Type::Str) { Ex* q = new StrToRealEx(lower(a)); return q; } }
      if (t->k == Type::Str) { if (f->k == Type::Str) return lower(a); if (f->bits()) return new IToStrEx(lower(a)); if (f->aggr()) return new BitsToAgg(lower(a), f, t); }
      if (t->handle()) return lower(a);
      if (t->aggr()) { if (a->op == BO::Stream || b->flag) { return new BitsToAgg(lower(a), f, t); } return new ArrConvEx(lower(a), f, t, b->loc); }
      break; }
    case BO::Bin: if (t->isReal()) return new RBinEx(b->t, lower(b->k[0]), lower(b->k[1])); break;
    case BO::Un: if (t->isReal()) return new RNegEx(lower(b->k[0])); break;
    case BO::Cond: { Ex *c = lowerBool(b->k[0]), *x = lower(b->k[1]), *y = lower(b->k[2]); if (t->isReal()) return new RCondEx(c, x, y); return new VCondEx(c, x, y, t); }
    case BO::StrCat: { auto* e = new StrCatEx; for (BX* k : b->k) e->k.push_back(lower(k)); return e; }
    case BO::Repl: return new StrReplEx(lower(b->k[0]), idxEv(b->k[1]));
    case BO::Agg: {
      auto* e = new AggEx; e->t = t; e->splice = b->flag; e->loc = b->loc; e->dflt = b->aux ? lower((BX*)b->aux) : nullptr; for (BX* k : b->k) { e->k.push_back(lower(k)); e->arr.push_back(b->flag && !(k->ty == t->el || tyEquiv(k->ty, t->el)) && (k->ty->k == Type::Fixed || k->ty->k == Type::Dyn || k->ty->k == Type::Queue)); } return e; }
    case BO::Slice: {
      BX* a = b->k[0]; if (b->k.size() == 3) return new QSliceEx(lower(a), idxEv(b->k[1]), idxEv(b->k[2]), a->ty, t); IdxEv i; if (b->k.size() == 2) i = idxEv(b->k[1]); return new SliceEx(lower(a), i, b->n, b->n2, b->sw, t); }
    case BO::Stream: { auto* e = new StreamEx; e->rev = b->t == T::Shl; e->n = (u32)b->n; e->t = t; e->fixed = !b->flag; for (BX* k : b->k) { e->k.push_back(lower(k)); e->ty.push_back(k->ty); } return W(e); }
    case BO::NewArr: return new NewArrEx(idxEv(b->k[0]), b->k.size() > 1 ? lower(b->k[1]) : nullptr, t);
    case BO::NewCopy: return new NewCopyEx(lower(b->k[0]));
    case BO::New: { auto* e = new NewEx; e->cls = t->cls; if (b->fn) { BX c = *b; c.op = BO::Call; c.flag = false; c.flag2 = true; e->ctor = (CallEx*)lowerCall(&c); } return e; }
    case BO::Call: return W(lowerCall(b));
    case BO::Sys: return W(lowerSys(b));
    case BO::Method: return W(lowerMethod(b));
    case BO::LhsVal: if (b->aux) return (Ex*)b->aux; return W(new LhsEx);
    case BO::IncDec: return W(new IncDecEx(lowerL(b->k[0]), lower(b->k[1]), b->flag));
    case BO::AssignE: return W(new IncDecEx(lowerL(b->k[0]), lower(b->k[1]), false));
    case BO::Clk: if (Ex* e = lowerClk(b)) return W(e); break;
    case BO::Randomize: return W(lowerRandomize(b));
    case BO::ModR: case BO::ScopeR: case BO::TypeR: case BO::Func: case BO::Dollar: err(b->loc, "this name has no value here"); throw CompileError{};
    default: break;
  }
  err(b->loc, "internal: cannot lower expression (op %d, %s)", (int)b->op, tyName(t).c_str()); throw CompileError{};
}

// ---------------------------------------------------------------- 좌변
Lx* Elab::lowerL(BX* b) {
  switch (b->op) {
    case BO::Sig: { Signal* s = b->sig; u32 leaf = (u32)b->n; i64 lsb = 0; bool part = false; rootSig(s, leaf, lsb, part); auto* l = new SigLx; l->l.sig = s; l->l.leaf = leaf; l->l.v = subValue(s, leaf, part ? nullptr : b->ty); l->l.lsb = lsb; l->l.part = part; l->l.w = b->ty->w; return l; }
    case BO::Local: { int d = depthOf(b->sym); if (b->sym->isRef) return new RefLx(d, b->sym->slot, b->ty->w); return new LocalLx(d, b->sym->slot, b->ty->w); }
    case BO::Prop: return new PropLx(lower(b->k[0]), (u32)b->n, b->ty->w, b->loc);
    case BO::VifSig: return new VifLx(lower(b->k[0]), b->name, b->ty, b->loc);
    case BO::Elem: { BX* a = b->k[0]; if (a->ty->k == Type::Assoc) return new AssocLx(lowerL(a), lower(b->k[1]), a->ty, b->ty->w, b->loc); return new ElemLx(lowerL(a), idxEv(b->k[1]), a->ty, b->ty->w, b->loc); }
    case BO::Field: if (b->k[0]->ty->isUnion) return unionFieldL(b); return new FieldLx(lowerL(b->k[0]), (u32)b->n, b->k[0]->ty);
    case BO::Sel: { auto* s = new SelLx(lowerL(b->k[0]), b->n, 0, b->sw, b->k[0]->ty->w); if (b->k.size() > 1) { s->i = idxEv(b->k[1]); s->mul = b->n2; } else if (b->n2) return tagCheckL(b, s); return s; }
    case BO::Conv: return lowerL(b->k[0]);
    default: err(b->loc, "invalid assignment target"); throw CompileError{};
  }
}

// ---------------------------------------------------------------- 감도
static Dep sigDep(Signal* s, u32 leaf, const Type* t) { Dep d; i64 lsb = 0; bool part = false; rootSig(s, leaf, lsb, part); d.sig = s; d.l0 = leaf; d.l1 = leaf + std::max(1u, t->leaves) - 1; d.lo = part ? (i32)lsb : 0; d.hi = part ? (i32)(lsb + t->w - 1) : -1; return d; }
void Elab::deps(BX* b, vector<Dep>& d, bool lhsIdx) {
  if (!b || b->isConst) return;
  if (lhsIdx) {   // 좌변에서 읽히는 부분(인덱스)만
    if (b->op == BO::Elem || b->op == BO::Sel || b->op == BO::Slice) { deps(b->k[0], d, true); for (size_t i = 1; i < b->k.size(); i++) deps(b->k[i], d); return; }
    if (b->op == BO::Prop || b->op == BO::VifSig) { deps(b->k[0], d); return; } if (b->op == BO::Concat || b->op == BO::Agg || b->op == BO::Field || b->op == BO::Stream || b->op == BO::StrIdx) { for (BX* k : b->k) deps(k, d, true); return; } return; }
  switch (b->op) {
    case BO::Sig: if (b->sig->flags & SF_CONST) return; d.push_back(sigDep(b->sig, (u32)b->n, b->ty)); return;
    case BO::Local: { Dep x; x.lx = lowerL(b); d.push_back(x); return; }
    case BO::Prop: case BO::VifSig: { deps(b->k[0], d); Dep x; x.lx = lowerL(b); d.push_back(x); return; }
    case BO::Sel: case BO::Elem: case BO::Field: {   // 상수로 고정된 위치면 그 부분만
      Signal* s; u32 lf, w; i64 ls; bool p; if (sigRef(b, s, lf, ls, w, p)) { Dep x = sigDep(s, lf, p ? tyLogic : b->ty); if (p) { i32 base = x.hi >= 0 ? x.lo : 0; x.lo = base + (i32)ls; x.hi = x.lo + (i32)w - 1; } if (!(s->flags & SF_CONST)) d.push_back(x); return; } break; }
    case BO::Method: if (b->aux) { deps(b->k[0], d); WithInfo* wi = (WithInfo*)b->aux; vector<Dep> t; deps(wi->e, t); for (auto& x : t) if (x.sig != wi->it && x.sig != wi->ix) d.push_back(x); return; } if (*b->name == "triggered") { Dep x; x.obj = lower(b->k[0]); d.push_back(x); return; } break;
    case BO::Call: if (depFn && b->fn->decl) { bool seen = false; for (auto* f : depSeen) if (f == b->fn) seen = true; if (!seen) { depSeen.push_back(b->fn); fnDeps(b->fn, d); } } break;
    case BO::IncDec: case BO::AssignE: deps(b->k[0], d, true); deps(b->k[1], d); return;
    case BO::Clk: clkDeps(b, d); return;
    default: break;
  }
  for (BX* k : b->k) deps(k, d); if (b->op == BO::Agg && b->aux) deps((BX*)b->aux, d);
}
