// $display 계열의 형식 처리
#include "sys.h"
#include "net.h"
#include <cmath>

string strengthStr(Signal* s, u32 leaf, u32 bit);
int tfUnit = 100, tfPrec = 0, tfWidth = 20; string tfSuffix;
void tfReset() { tfUnit = sim.prec; tfPrec = 0; tfWidth = 20; tfSuffix.clear(); }
static string pad(string s, int width, bool zero, bool left) { if (width > (int)s.size()) { if (left) s.append((size_t)width - s.size(), ' '); else if (zero) { size_t p = !s.empty() && (s[0] == '-' || s[0] == '+') ? 1 : 0; s.insert(p, (size_t)width - s.size(), '0'); } else s.insert(0, (size_t)width - s.size(), ' '); } return s; }
static int decWidth(u32 w, bool sg) { int n = (int)std::floor((w - (sg ? 1 : 0)) * 0.30102999566398119521) + 1; return sg ? n + 1 : n; }
// width: -1이면 지정 없음. zero: %0...
string fmtBits(const Value& v, bool sg, char c, int width, bool zero, bool left) {
  const u64* s = v.words(); u32 w = v.w, n = nW(w);
  if (c == 'd') {
    string r; bool x = false, z = false, all1 = true; for (u32 i = 0; i < n; i++) { u64 m = i == n - 1 ? topMask(w) : ~0ull; if (s[i] & s[n + i]) x = true; if (~s[i] & s[n + i]) z = true; if ((s[n + i] & m) != m) all1 = false; }
    if (x) r = all1 && !z ? "x" : "X"; else if (z) r = all1 ? "z" : "Z"; else if (w <= 64) r = sg ? std::to_string(sext(s[0], w)) : std::to_string(s[0]); else r = wv::dec(s, w, sg);
    if (width < 0) width = zero ? 0 : decWidth(w, sg); return pad(r, width, zero && !(x || z), left); }
  int bits = c == 'b' ? 1 : c == 'o' ? 3 : 4; string r; for (i64 p = ((i64)w - 1) / bits * bits; p >= 0; p -= bits) { int d = 0, xs = 0, zs = 0, k = 0; for (int j = 0; j < bits && p + j < (i64)w; j++) { V2 b = wv::bit(s, w, (u32)(p + j)); k++; if (b.b) { if (b.a) xs++; else zs++; } else d |= (int)b.a << j; } r += xs ? (xs == k ? 'x' : 'X') : zs ? (zs == k ? 'z' : 'Z') : "0123456789abcdef"[d]; }
  if (zero) { size_t p = 0; while (p + 1 < r.size() && r[p] == '0') p++; r.erase(0, p); } return pad(r, width, zero, left);
}
static string bytesOf(const Value& v, bool trim) {   // 앞쪽의 0은 빈칸으로 채우거나(trim이면) 버리고, 글자 뒤의 0은 빈칸으로 쓴다
  string r; for (i64 p = ((i64)v.w - 1) / 8 * 8; p >= 0; p -= 8) { int c = 0; for (int j = 0; j < 8 && p + j < (i64)v.w; j++) { V2 b = wv::bit(v.words(), v.w, (u32)(p + j)); if (b.a && !b.b) c |= 1 << j; } if (c) r += (char)c; else if (!trim || !r.empty()) r += ' '; } return r;
}
static string p10(double) = delete;
string fmtTime(const Value& v, bool sg, int width, bool zero, Scope* sc, int prec) {   // 정수는 Icarus처럼 남는 자리를 버린다
  if (tfUnit == 100) tfReset(); struct K { int o = tfPrec; ~K() { tfPrec = o; } } keep; if (prec >= 0) tfPrec = prec; if (width < 0) width = zero ? 0 : tfWidth; string r; int u = sc ? sc->unitExp : sim.prec;
  if (v.k == VK::Real) r = strf("%.*f", tfPrec, v.r * std::pow(10.0, u - tfUnit)); else if (v.hasX()) r = fmtBits(v, false, 'd', 0, true, false);
  else {   // 폭에 제한이 없도록 십진 글자열에서 소수점을 옮긴다
    string s = wv::dec(v.words(), v.w, sg); bool neg = s[0] == '-'; if (neg) s.erase(0, 1); int k = u - tfUnit + tfPrec; if (s == "0") {} else if (k >= 0) s.append((size_t)k, '0'); else { size_t m = (size_t)-k; s = s.size() > m ? s.substr(0, s.size() - m) : "0"; }
    while ((int)s.size() <= tfPrec) s.insert(0, "0"); if (tfPrec) s.insert(s.size() - (size_t)tfPrec, "."); r = (neg ? "-" : "") + s; }
  return pad(r + tfSuffix, width, false, false);
}
string fmtP(const Value& v, const Type* t, bool nested) {
  if (t->k == Type::Enum) { for (auto& e : t->en) if (e.v.k == VK::Int && v.k == VK::Int && wv::same(e.v.words(), v.words(), v.w)) return *e.name; return fmtBits(v, t->sg, 'd', 0, true, false); }
  if (t->k == Type::PStruct && t->isUnion) { u32 c = 0, tw = t->tagged ? t->w - (u32)t->l : 0; if (tw) { u64 q[2]; wv::extract(q, tw, v.words(), v.w, t->l); if (q[1] || q[0] >= t->f.size()) return "'{" + string("x:x}"); c = (u32)q[0]; } const Field& f = t->f[c]; if (f.ty->k == Type::Void) return "'{" + *f.name + ":void}"; u64* q = WTMP(f.ty->w); wv::extract(q, f.ty->w, v.words(), v.w, 0); return "'{" + *f.name + ":" + fmtP(Value::mkWide(f.ty->w, q), f.ty, true) + "}"; }
  if (t->k == Type::PStruct) { string r = "'{"; for (size_t i = 0; i < t->f.size(); i++) { u32 fw = t->f[i].ty->w; u64* q = WTMP(fw); wv::extract(q, fw, v.words(), v.w, t->f[i].off); r += (i ? ", " : "") + *t->f[i].name + ":" + fmtP(Value::mkWide(fw, q), t->f[i].ty, true); } return r + "}"; }
  if (t->bits()) { if (v.hasX()) return "'h" + fmtBits(v, false, 'h', 0, true, false); return fmtBits(v, t->sg, 'd', 0, true, false); }
  switch (v.k) {
    case VK::Real: return strf("%g", v.r); case VK::Str: return "\"" + v.str() + "\"";
    case VK::Obj: { if (!v.o) return "null"; if (v.o->otype != OT_CLASS) return "<handle>"; auto* c = (ClassObj*)v.o; if (nested) return "<" + (c->cls ? *c->cls->name : string("class")) + ">"; string r = "'{"; bool first = true; if (c->cls) for (auto* y : c->cls->props) { if (y->isStatic || y->idx >= c->p.size()) continue; r += (first ? "" : ", ") + *y->name + ":" + fmtP(c->p[y->idx], y->ty, true); first = false; } return r + "}"; }
    case VK::Agg: { string r = "'{"; if (t->k == Type::Struct && t->isUnion) { u32 c = t->tagged ? (u32)v.g->v.back().a : 0; if (t->f[c].ty->k == Type::Void) return r + *t->f[c].name + ":void}"; Value q; unionRead(v.g, c, q); return r + *t->f[c].name + ":" + fmtP(q, t->f[c].ty, true) + "}"; } if (t->k == Type::Struct) { for (size_t i = 0; i < t->f.size(); i++) r += (i ? ", " : "") + *t->f[i].name + ":" + fmtP(v.g->v[i], t->f[i].ty, true); return r + "}"; } if (v.g->k == Agg::Assoc) { bool first = true; for (auto& kv : *v.g->m) { Value k = keyVal(kv.first, t->key); r += (first ? "" : ", ") + (t->key ? fmtP(k, t->key, true) : fmtBits(k, false, 'd', 0, true, false)) + ":" + fmtP(kv.second, t->el, true); first = false; } return r + "}"; } for (size_t i = 0; i < v.g->size(); i++) r += (i ? ", " : "") + fmtP(v.g->at(i), t->el, true); return r + "}"; }
    default: return "?"; }
}
FmtArg mkArg(Elab* E, BX* b) { FmtArg a{b, nullptr, nullptr}; if (!b || (b->op == BO::Null && b->ty->k == Type::Void)) { a.b = nullptr; return a; } if (b->op == BO::TypeR || b->op == BO::ScopeR || b->op == BO::ModR || b->op == BO::Func) { if (b->op != BO::ScopeR) { E->err(b->loc, "invalid argument"); throw CompileError{}; } return a; } a.t = b->ty; if (b->ty->k == Type::Void) { E->err(b->loc, "argument has no value"); throw CompileError{}; } a.e = E->lower(b); return a; }
static string one(const FmtArg& a, char c, int width, bool zero, bool left, int prec, bool plus, Frame* f, Scope* sc, bool up = false) {
  if (!a.e) return a.b && a.b->op == BO::ScopeR ? hierName(a.b->sc) : ""; Value v; a.e->evv(f, v); const Type* t = a.t;
  switch (c) {
    case 'd': case 'h': case 'o': case 'b': {
      if (v.k == VK::Real) { if (std::isnan(v.r) || std::isinf(v.r)) return pad(strf("%g", v.r), width, false, left); double r = std::round(v.r); if (c == 'd') return pad(strf(plus ? "%+.0f" : "%.0f", r), width, zero, left); u64 q = std::fabs(r) < 9.2e18 ? (u64)(i64)r : 0; return fmtBits(Value::mkInt(64, q), true, c, width < 0 ? 0 : width, true, left); }
      if (v.k == VK::Str) { if (c == 'd' && false) return ""; const string& s = v.str(); Value q; vector<u64> w(nW((u32)std::max<size_t>(1, s.size()) * 8) * 2); u32 bw = (u32)std::max<size_t>(1, s.size()) * 8; for (size_t i = 0; i < s.size(); i++) { size_t b = (s.size() - 1 - i) * 8; w[b / 64] |= (u64)(u8)s[i] << (b % 64); } return fmtBits(Value::mkWide(bw, w.data()), false, c, width, zero, left); }
      if (v.k == VK::Obj) { if (!v.o) return pad("0", width, false, left); return pad(strf("%llx", (unsigned long long)(size_t)v.o), width, false, left); } if (v.k != VK::Int) return fmtP(v, t);
      string r = fmtBits(v, t->sg, c, width, zero, left); if (plus && c == 'd' && r.find('-') == string::npos) { size_t p = r.find_first_not_of(' '); if (p != string::npos && p > 0) r[p - 1] = '+'; else r.insert(0, "+"); } return r; }
    case 's': { if (v.k == VK::Str) return pad(v.str(), width, false, left); if (v.k == VK::Int) { if (a.b && a.b->isLit && a.b->name && a.b->op == BO::Const) { if (a.b->name->empty() && opt.gen >= 2006) return pad("", width, false, left); if (a.b->name->find('\0') == string::npos && !a.b->name->empty()) return pad(*a.b->name, width, false, left); } return pad(bytesOf(v, zero || width >= 0), width, false, left); } if (v.k == VK::Real) return strf("%g", v.r); return pad(fmtP(v, t), width, false, left); }
    case 'c': { int ch = v.k == VK::Str ? (v.str().empty() ? 0 : (u8)v.str()[0]) : v.k == VK::Int ? (int)(v.v2().a & ~v.v2().b & 255) : v.k == VK::Real ? (int)v.r : 0; return pad(string(1, (char)ch), width, false, left); }
    case 'e': case 'f': case 'g': { double d = v.k == VK::Real ? v.r : v.k == VK::Int ? wv::toReal(v.words(), v.w, t->sg) : v.k == VK::Str ? strtod(v.str().c_str(), nullptr) : 0; string fs = "%"; if (left) fs += '-'; if (plus) fs += '+'; if (zero && width > 0) fs += '0'; if (width > 0) fs += std::to_string(width); if (prec >= 0) fs += "." + std::to_string(prec); fs += up ? (char)toupper(c) : c; char buf[512]; snprintf(buf, sizeof buf, fs.c_str(), d); return buf; }
    case 't': return width > 0 ? pad(fmtTime(v, t->sg, 0, false, sc, prec), width, zero, left) : fmtTime(v, t->sg, width, zero, sc, prec);
    case 'p': return pad(fmtP(v, t), width, false, left);
    case 'u': case 'z': { string r; if (v.k != VK::Int) return ""; u32 n = nW(v.w), words = (v.w + 31) / 32; const u64* s = v.words(); for (u32 i = 0; i < words; i++) { u32 a = (u32)(s[i / 2] >> (i % 2 * 32)), b = (u32)(s[n + i / 2] >> (i % 2 * 32)); if (c == 'u') { a &= ~b; r.append((char*)&a, 4); } else { r.append((char*)&a, 4); r.append((char*)&b, 4); } } return r; }
    case 'v': { BX* b = a.b; Signal* s; u32 lf, w; i64 ls; bool p; if (b && gElab->sigRef(b, s, lf, ls, w, p)) { Lx* lx = gElab->lowerL(b); Loc l; lx->loc(nullptr, l); string r; for (u32 i = w; i-- > 0;) r += (r.empty() ? "" : "_") + strengthStr(l.sig, l.leaf, (u32)(l.part ? l.lsb : 0) + i); return r; } string r; if (v.k == VK::Int) for (u32 i = v.w; i-- > 0;) { V2 q = wv::bit(v.words(), v.w, i); r += (r.empty() ? "" : "_") + string(q.b ? (q.a ? "StX" : "HiZ") : q.a ? "St1" : "St0"); } return r; }
    default: return "";
  }
}
static string defFmt(const FmtArg& a, char def, Frame* f, Scope* sc) {
  if (!a.b) return " "; if (!a.e) return one(a, 's', -1, false, false, -1, false, f, sc); const Type* t = a.t; if (t->isReal()) { Value v; a.e->evv(f, v); if (a.b->op == BO::Sys && *a.b->name == "$realtime") return strf("%.*f", sc->unitExp - sc->precExp, v.r); return strf("%#g", v.r); } if (t->k == Type::Str) return one(a, 's', -1, false, false, -1, false, f, sc); if (t->bits()) return one(a, def, -1, false, false, -1, false, f, sc); return one(a, 'p', -1, false, false, -1, false, f, sc);
}
string formatArgs(const vector<FmtArg>& a, size_t i0, char def, Frame* f, Scope* sc, SrcLoc l, const char* name, bool firstIsFmt) {
  string o; for (size_t i = i0; i < a.size(); i++) {
    bool isF = (firstIsFmt && i == i0) || (a[i].b && a[i].b->isConst && a[i].b->cv.k != VK::None && a[i].b->isLit && gElab->isStrLit(a[i].b)) || (a[i].t && a[i].t->k == Type::Str && !(a[i].b && a[i].b->isConst)); if (!isF) { o += defFmt(a[i], def, f, sc); continue; }
    string fs; { Value v; if (a[i].e) { const Value* p = a[i].e->evp(f, v); fs = p->k == VK::Str ? p->str() : p->k == VK::Int ? bytesOf(*p, true) : ""; } } size_t n = fs.size(); if (fs.find('%') == string::npos) { o += fs; continue; }
    for (size_t p = 0; p < n; p++) {
      if (fs[p] != '%') { o += fs[p]; continue; } size_t st = p++; bool left = false, zero = false, plus = false; int width = -1, prec = -1; while (p < n && (fs[p] == '-' || fs[p] == '+')) { (fs[p] == '-' ? left : plus) = true; p++; } if (p < n && fs[p] == '0') { zero = true; p++; } while (p < n && isdigit((u8)fs[p])) { width = (width < 0 ? 0 : width) * 10 + fs[p++] - '0'; } if (p < n && fs[p] == '.') { p++; prec = 0; while (p < n && isdigit((u8)fs[p])) prec = prec * 10 + fs[p++] - '0'; }
      if (p >= n) { o += fs.substr(st); break; } char c = (char)tolower(fs[p]); if (c == 'x') c = 'h';
      if (c == '%') { o += '%'; continue; } if (c == 'm') { o += pad(hierName(sc), width, false, left); continue; } if (c == 'l') { o += "work." + (sc->mod ? *sc->mod->name : string("$unit")); continue; }
      if (!strchr("dhobscefgtpuzv", c)) { string bad = fs.substr(st, p - st + 1); outStr(1, strf("WARNING: %s: unknown format %s<%s>.\n", locStr(l).c_str(), name, bad.c_str())); o += "<" + bad + ">"; continue; }
      if (i + 1 >= a.size()) { string bad = fs.substr(st, p - st + 1); outStr(1, strf("WARNING: %s: missing argument for %s<%s>.\n", locStr(l).c_str(), name, bad.c_str())); o += "<" + bad + ">"; continue; }
      i++; if (!a[i].b) { o += strchr("dhob", c) ? fmtBits(Value::mkInt(8, 32), false, c, width, zero, left) : " "; continue; } if ((c == 'e' || c == 'f' || c == 'g') && zero && width < 0) zero = false; o += one(a[i], c, width, zero, left, prec, plus, f, sc, isupper((u8)fs[p])); } }
  return o;
}
string Elab::constFormat(const vector<ast::Expr*>& a, Scope* s) { vector<FmtArg> v; for (ast::Expr* e : a) v.push_back(mkArg(this, e ? bind(e, s) : nullptr)); return formatArgs(v, 0, 'd', nullptr, s, a.empty() ? SrcLoc{} : a[0]->loc, "elaboration task", false); }
