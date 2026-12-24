#include "value.h"
#include <cmath>
#include <algorithm>

namespace wv {
void allX(u64* d, u32 w) { u32 n = nW(w); for (u32 i = 0; i < n; i++) d[i] = d[n + i] = ~0ull; d[n - 1] = d[2 * n - 1] = topMask(w); }
void allZ(u64* d, u32 w) { u32 n = nW(w); for (u32 i = 0; i < n; i++) { d[i] = 0; d[n + i] = ~0ull; } d[2 * n - 1] = topMask(w); }
static void resize1(u64* d, u32 dw, const u64* s, u32 sw, bool sg) {
  u32 dn = nW(dw), sn = nW(sw), n = std::min(dn, sn);
  for (u32 i = 0; i < n; i++) d[i] = s[i];
  for (u32 i = n; i < dn; i++) d[i] = 0;
  if (sg && dw > sw && (s[(sw - 1) / 64] >> ((sw - 1) % 64) & 1)) {
    if (sw % 64) d[sn - 1] |= ~0ull << (sw % 64);
    for (u32 i = sn; i < dn; i++) d[i] = ~0ull;
  }
  d[dn - 1] &= topMask(dw);
}
void resize(u64* d, u32 dw, const u64* s, u32 sw, bool sg) { resize1(d, dw, s, sw, sg); resize1(d + nW(dw), dw, s + nW(sw), sw, sg); }
static inline u64 word(const u64* s, u32 sn, i64 i) { return i >= 0 && i < (i64)sn ? s[i] : 0; }
static void ext1(u64* d, u32 dw, const u64* s, u32 sw, i64 lsb) {
  u32 dn = nW(dw), sn = nW(sw); i64 q = lsb >= 0 ? lsb / 64 : -((-lsb + 63) / 64); u32 r = (u32)(lsb - q * 64);
  for (u32 i = 0; i < dn; i++) { u64 v = word(s, sn, q + i) >> r; if (r) v |= word(s, sn, q + i + 1) << (64 - r); d[i] = v; }
  d[dn - 1] &= topMask(dw);
}
void extract0(u64* d, u32 dw, const u64* s, u32 sw, i64 lsb) {
  if (lsb >= (i64)sw || lsb + (i64)dw <= 0) { zero(d, dw); return; }
  ext1(d, dw, s, sw, lsb); ext1(d + nW(dw), dw, s + nW(sw), sw, lsb);
}
void extract(u64* d, u32 dw, const u64* s, u32 sw, i64 lsb) {
  if (lsb >= (i64)sw || lsb + (i64)dw <= 0) { allX(d, dw); return; }
  extract0(d, dw, s, sw, lsb);
  if (lsb < 0) for (i64 i = 0; i < -lsb; i++) setBit(d, dw, (u32)i, 1, 1);
  if (lsb + (i64)dw > (i64)sw) for (i64 i = (i64)sw - lsb; i < (i64)dw; i++) setBit(d, dw, (u32)i, 1, 1);
}
static void ins1(u64* d, u32 dw, const u64* s, u32 sw, i64 lsb) {
  i64 lo = std::max<i64>(lsb, 0), hi = std::min<i64>(lsb + sw, dw);
  for (i64 i = lo; i < hi;) {   // 목적지 워드 단위로 처리
    u32 wi = (u32)(i / 64), bo = (u32)(i % 64); u32 cnt = (u32)std::min<i64>(64 - bo, hi - i); i64 so = i - lsb;
    u64 v = s[so / 64] >> (so % 64); if (so % 64 && so / 64 + 1 < (i64)nW(sw)) v |= s[so / 64 + 1] << (64 - so % 64);
    u64 m = maskW(cnt) << bo; d[wi] = (d[wi] & ~m) | (v << bo & m); i += cnt;
  }
}
void insert(u64* d, u32 dw, const u64* s, u32 sw, i64 lsb) { ins1(d, dw, s, sw, lsb); ins1(d + nW(dw), dw, s + nW(sw), sw, lsb); }

void add(u64* d, const u64* x, const u64* y, u32 w) {
  if (hasX(x, w) || hasX(y, w)) return allX(d, w);
  u32 n = nW(w); unsigned __int128 c = 0; for (u32 i = 0; i < n; i++) { c += (unsigned __int128)x[i] + y[i]; d[i] = (u64)c; c >>= 64; d[n + i] = 0; } d[n - 1] &= topMask(w);
}
void sub(u64* d, const u64* x, const u64* y, u32 w) {
  if (hasX(x, w) || hasX(y, w)) return allX(d, w);
  u32 n = nW(w); u64 br = 0; for (u32 i = 0; i < n; i++) { unsigned __int128 t = (unsigned __int128)x[i] - y[i] - br; d[i] = (u64)t; br = (t >> 64) ? 1 : 0; d[n + i] = 0; } d[n - 1] &= topMask(w);
}
void neg(u64* d, const u64* x, u32 w) { if (hasX(x, w)) return allX(d, w); u32 n = nW(w); u64 c = 1; for (u32 i = 0; i < n; i++) { u64 t = ~x[i] + c; c = c && t == 0; d[i] = t; d[n + i] = 0; } d[n - 1] &= topMask(w); }
void mul(u64* d, const u64* x, const u64* y, u32 w) {
  if (hasX(x, w) || hasX(y, w)) return allX(d, w);
  u32 n = nW(w); u64* t = (u64*)alloca(n * 8); memset(t, 0, n * 8);
  for (u32 i = 0; i < n; i++) { u64 c = 0; if (!x[i]) continue; for (u32 j = 0; i + j < n; j++) { unsigned __int128 p = (unsigned __int128)x[i] * y[j] + t[i + j] + c; t[i + j] = (u64)p; c = (u64)(p >> 64); } }
  memcpy(d, t, n * 8); memset(d + n, 0, n * 8); d[n - 1] &= topMask(w);
}
// 부호 없는 나눗셈(32비트 자리 단위 Knuth D)
static void udiv(u64* q, u64* r, const u64* x, const u64* y, u32 n) {
  int m = n * 2; const u32* xx = (const u32*)x; const u32* yy = (const u32*)y; int xl = m, yl = m;
  while (xl && !xx[xl - 1]) xl--; while (yl && !yy[yl - 1]) yl--;
  if (q) memset(q, 0, n * 8);
  if (r) memset(r, 0, n * 8);
  if (xl < yl) { if (r) memcpy(r, x, n * 8); return; }
  u32* qq = (u32*)alloca((m + 1) * 4); memset(qq, 0, (m + 1) * 4);
  if (yl == 1) { u64 rem = 0; for (int i = xl - 1; i >= 0; i--) { u64 c = rem << 32 | xx[i]; qq[i] = (u32)(c / yy[0]); rem = c % yy[0]; } if (q) memcpy(q, qq, n * 8); if (r) r[0] = rem; return; }
  int s = __builtin_clz(yy[yl - 1]); u32* vn = (u32*)alloca(yl * 4); u32* un = (u32*)alloca((xl + 1) * 4);
  for (int i = yl - 1; i > 0; i--) vn[i] = (u32)((((u64)yy[i] << 32 | yy[i - 1]) << s) >> 32); vn[0] = yy[0] << s;
  un[xl] = s ? xx[xl - 1] >> (32 - s) : 0; for (int i = xl - 1; i > 0; i--) un[i] = (u32)((((u64)xx[i] << 32 | xx[i - 1]) << s) >> 32); un[0] = xx[0] << s;
  for (int j = xl - yl; j >= 0; j--) {
    u64 num = (u64)un[j + yl] << 32 | un[j + yl - 1], qh = num / vn[yl - 1], rh = num % vn[yl - 1];
    while (qh >= (1ull << 32) || qh * vn[yl - 2] > (rh << 32 | un[j + yl - 2])) { qh--; rh += vn[yl - 1]; if (rh >= (1ull << 32)) break; }
    i64 bw = 0; u64 c = 0; for (int i = 0; i < yl; i++) { u64 p = qh * vn[i] + c; c = p >> 32; i64 t = (i64)un[i + j] - bw - (i64)(p & 0xffffffff); un[i + j] = (u32)t; bw = t < 0 ? 1 : 0; }
    i64 t = (i64)un[j + yl] - bw - (i64)c; un[j + yl] = (u32)t; qq[j] = (u32)qh;
    if (t < 0) { qq[j]--; u64 cc = 0; for (int i = 0; i < yl; i++) { cc += (u64)un[i + j] + vn[i]; un[i + j] = (u32)cc; cc >>= 32; } un[j + yl] += (u32)cc; }
  }
  if (q) memcpy(q, qq, n * 8);
  if (r) { u32* rr = (u32*)r; for (int i = 0; i < yl; i++) rr[i] = (u32)(((u64)un[i + 1] << 32 | un[i]) >> s); }
}
void divmod(u64* q, u64* r, const u64* x, const u64* y, u32 w, bool sg) {
  u32 n = nW(w); bool yz = true; for (u32 i = 0; i < n; i++) if (y[i]) yz = false;
  if (hasX(x, w) || hasX(y, w) || yz) { if (q) allX(q, w); if (r) allX(r, w); return; }
  u64 *tx = WTMP(w), *ty = WTMP(w); bool nx = sg && (x[(w - 1) / 64] >> ((w - 1) % 64) & 1), ny = sg && (y[(w - 1) / 64] >> ((w - 1) % 64) & 1);
  if (nx) neg(tx, x, w); else copy(tx, x, w); if (ny) neg(ty, y, w); else copy(ty, y, w);
  u64 *tq = WTMP(w), *tr = WTMP(w); udiv(tq, tr, tx, ty, n); memset(tq + n, 0, n * 8); memset(tr + n, 0, n * 8);
  if (q) { if (nx != ny) neg(q, tq, w); else copy(q, tq, w); }
  if (r) { if (nx) neg(r, tr, w); else copy(r, tr, w); }
}
void pow(u64* d, const u64* x, u32 w, bool xs, const u64* y, u32 yw, bool ys) {
  if (hasX(x, w) || hasX(y, yw)) return allX(d, w);
  u32 n = nW(w), yn = nW(yw); bool yneg = ys && (y[(yw - 1) / 64] >> ((yw - 1) % 64) & 1);
  bool xz = true, xone = x[0] == 1, xm1 = xs; for (u32 i = 0; i < n; i++) { if (x[i]) xz = false; if (i && x[i]) xone = false; if (x[i] != (i == n - 1 ? topMask(w) : ~0ull)) xm1 = false; }
  if (yneg) {
    if (xz) return allX(d, w); zero(d, w); if (xone) d[0] = 1; else if (xm1) { if (y[0] & 1) copy(d, x, w); else d[0] = 1; } return; }
  u64 *b = WTMP(w), *r = WTMP(w); copy(b, x, w); zero(r, w); r[0] = 1; r[n - 1] &= topMask(w);
  int top = -1; for (int i = (int)yn - 1; i >= 0 && top < 0; i--) if (y[i]) top = i * 64 + 63 - __builtin_clzll(y[i]);
  for (int i = 0; i <= top; i++) { if (y[i / 64] >> (i % 64) & 1) mul(r, r, b, w); mul(b, b, b, w); }
  copy(d, r, w);
}
static void shl1(u64* d, const u64* x, u32 w, u64 s) { int n = nW(w); if (s >= w) { memset(d, 0, n * 8); return; } int q = s / 64, r = s % 64; for (int i = n - 1; i >= 0; i--) { u64 v = i - q >= 0 ? x[i - q] << r : 0; if (r && i - q - 1 >= 0) v |= x[i - q - 1] >> (64 - r); d[i] = v; } d[n - 1] &= topMask(w); }
void shl(u64* d, const u64* x, u32 w, u64 s) { shl1(d, x, w, s); shl1(d + nW(w), x + nW(w), w, s); }
static void shr1(u64* d, const u64* x, u32 w, u64 s, bool ar) {
  int n = nW(w); bool f = ar && (x[(w - 1) / 64] >> ((w - 1) % 64) & 1); u64 fill = f ? ~0ull : 0;
  if (s >= w) { for (int i = 0; i < n; i++) d[i] = fill; d[n - 1] &= topMask(w); return; }
  int q = s / 64, r = s % 64; auto g = [&](int i) -> u64 { if (i >= n) return fill; u64 v = x[i]; if (i == n - 1 && f) v |= ~topMask(w); return v; };
  for (int i = 0; i < n; i++) { u64 v = g(i + q) >> r; if (r) v |= g(i + q + 1) << (64 - r); d[i] = v; } d[n - 1] &= topMask(w);
}
void shr(u64* d, const u64* x, u32 w, u64 s, bool ar) { shr1(d, x, w, s, ar); shr1(d + nW(w), x + nW(w), w, s, ar); }
int cmp(const u64* x, const u64* y, u32 w, bool sg) {
  int n = nW(w); if (sg) { bool nx = x[(w - 1) / 64] >> ((w - 1) % 64) & 1, ny = y[(w - 1) / 64] >> ((w - 1) % 64) & 1; if (nx != ny) return nx ? -1 : 1; }
  for (int i = n - 1; i >= 0; i--) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1; return 0;
}
int redOr(const u64* s, u32 w) { u32 n = nW(w); u64 x = 0; for (u32 i = 0; i < n; i++) { if (s[i] & ~s[n + i]) return 1; x |= s[n + i]; } return x ? 2 : 0; }
int redAnd(const u64* s, u32 w) { u32 n = nW(w); u64 x = 0; for (u32 i = 0; i < n; i++) { u64 m = i == n - 1 ? topMask(w) : ~0ull; if (~s[i] & ~s[n + i] & m) return 0; x |= s[n + i]; } return x ? 2 : 1; }
int redXor(const u64* s, u32 w) { u32 n = nW(w); if (hasX(s, w)) return 2; u64 x = 0; for (u32 i = 0; i < n; i++) x ^= s[i]; return __builtin_popcountll(x) & 1; }
string dec(const u64* s, u32 w, bool sg) {
  u32 n = nW(w); bool ng = sg && (s[(w - 1) / 64] >> ((w - 1) % 64) & 1); u64* t = WTMP(w); if (ng) neg(t, s, w); else copy(t, s, w);
  string r; for (;;) { u64 rem = 0; bool z = true; for (int i = (int)n - 1; i >= 0; i--) { unsigned __int128 c = (unsigned __int128)rem << 64 | t[i]; t[i] = (u64)(c / 1000000000000000000ull); rem = (u64)(c % 1000000000000000000ull); if (t[i]) z = false; }
    char b[24]; if (z) { snprintf(b, sizeof b, "%lu", rem); r.insert(0, b); break; } snprintf(b, sizeof b, "%018lu", rem); r.insert(0, b); }
  return ng ? "-" + r : r;
}
void fromDec(u64* d, u32 w, const char* s, size_t len) {
  u32 n = nW(w); zero(d, w); for (size_t k = 0; k < len; k++) { if (s[k] == '_') continue; u64 c = s[k] - '0'; for (u32 i = 0; i < n; i++) { unsigned __int128 p = (unsigned __int128)d[i] * 10 + c; d[i] = (u64)p; c = (u64)(p >> 64); } } d[n - 1] &= topMask(w);
}
double toReal(const u64* s, u32 w, bool sg) {   // x/z 비트는 0으로 본다
  u32 n = nW(w); u64* t = WTMP(w); for (u32 i = 0; i < n; i++) { t[i] = s[i] & ~s[n + i]; t[n + i] = 0; } bool ng = sg && (t[(w - 1) / 64] >> ((w - 1) % 64) & 1); if (ng) neg(t, t, w);
  double r = 0; for (int i = (int)n - 1; i >= 0; i--) r = r * 18446744073709551616.0 + (double)t[i]; return ng ? -r : r;
}
void fromReal(u64* d, u32 w, double r) {
  u32 n = nW(w); if (std::isnan(r) || std::isinf(r)) { allX(d, w); return; } zero(d, w); r = std::round(r); bool ng = r < 0; if (ng) r = -r; if (r < 1) return;
  int e; double m = std::frexp(r, &e); u64 mant = (u64)std::ldexp(m, 53); int sh = e - 53; if (sh <= 0) d[0] = mant >> -sh; else { u32 q = sh / 64, b = sh % 64; if (q < n) d[q] = mant << b; if (b && q + 1 < n) d[q + 1] = mant >> (64 - b); }
  d[n - 1] &= topMask(w); if (ng) neg(d, d, w);
}
}  // namespace wv

Obj::~Obj() {}
Value Value::mkX(u32 w) { Value v; v.k = VK::Int; v.w = w; if (w <= 64) v.a = v.b = maskW(w); else { v.p = (u64*)malloc(nW(w) * 16); wv::allX(v.p, w); } return v; }
Value Value::mkZ(u32 w) { Value v; v.k = VK::Int; v.w = w; if (w <= 64) { v.a = 0; v.b = maskW(w); } else { v.p = (u64*)malloc(nW(w) * 16); wv::allZ(v.p, w); } return v; }
void Value::assign(const Value& v) {
  k = v.k; aux = v.aux; w = v.w;
  switch (k) {
    case VK::Int: if (w > 64) { p = (u64*)malloc(nW(w) * 16); memcpy(p, v.p, nW(w) * 16); } else { a = v.a; b = v.b; } break;
    case VK::Str: s = v.s; if (s) s->ref++; break;
    case VK::Obj: o = v.o; if (o) o->ref++; break;
    case VK::Agg: g = new Agg(*v.g); break;
    default: a = v.a; b = v.b;
  }
}
void Value::drop() {
  switch (k) {
    case VK::Int: if (w > 64) free(p); break;
    case VK::Str: if (s && --s->ref == 0) delete s; break;
    case VK::Obj: if (o && --o->ref == 0) delete o; break;
    case VK::Agg: delete g; break;
    default:;
  }
  k = VK::None;
}
Agg::Agg(const Agg& o) : k(o.k), ut(o.ut) {
  if (o.m) m = new std::map<AKey, Value>(*o.m);
  if (o.dflt) dflt = new Value(*o.dflt);
  v.assign(o.v.begin() + o.head, o.v.end());
}
Agg::~Agg() { delete m; delete dflt; }

bool parseBased(const string& t, char base, u32 w, bool ext, u64* out) {   // t: 자릿수만
  wv::zero(out, w);
  if (t.empty()) return false;
  if (base == 'd') {
    if (t.size() == 1 && strchr("xXzZ?", t[0])) { if (tolower(t[0]) == 'x') wv::allX(out, w); else wv::allZ(out, w); return true; }
    string d; for (char c : t) if (c != '_') { if (!isdigit((u8)c)) return false; d += c; }
    if (d.empty()) return false; wv::fromDec(out, w, d.data(), d.size()); return true;
  }
  u32 bits = base == 'b' ? 1 : base == 'o' ? 3 : 4; u64 pos = 0; char top = '0';
  for (size_t i = t.size(); i-- > 0;) {
    char c = tolower(t[i]); if (c == '_') continue; int v; bool x = c == 'x', z = c == 'z' || c == '?';
    if (x || z) v = 0; else if (isdigit((u8)c)) v = c - '0'; else if (c >= 'a' && c <= 'f') v = c - 'a' + 10; else return false;
    if (v >= 1 << bits) return false;
    for (u32 k = 0; k < bits; k++, pos++) if (pos < w) wv::setBit(out, w, (u32)pos, x ? 1 : z ? 0 : v >> k & 1, x || z);
    top = c;
  }
  if (ext && (top == 'x' || top == 'z' || top == '?')) for (; pos < w; pos++) wv::setBit(out, w, (u32)pos, top == 'x', 1);
  return true;
}
string valToBin(const Value& v) { string r; for (u32 i = v.w; i-- > 0;) { V2 b = wv::bit(v.words(), v.w, i); r += b.b ? (b.a ? 'x' : 'z') : (b.a ? '1' : '0'); } return r; }
