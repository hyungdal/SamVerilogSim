// system task와 system function
#include "sys.h"
#include <sys/stat.h>
#include "net.h"
#include <cerrno>
#include <cmath>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
using namespace ast;

// ---------------------------------------------------------------- 출력과 파일
static FILE* fds[64]; static FILE* mcds[31]; static bool fdInit = false;
static void initFds() { if (fdInit) return; fdInit = true; fds[0] = stdin; fds[1] = stdout; fds[2] = stderr; mcds[0] = stdout; }
FILE* fdFile(u32 fd) { initFds(); if (fd >> 31) { u32 k = fd & 0x7fffffff; return k < 64 ? fds[k] : nullptr; } for (int i = 0; i < 31; i++) if (fd == 1u << i) return mcds[i]; return nullptr; }
// 파일 입출력 오류. $ferror는 마지막 입출력 작업의 errno를 돌려준다 (21.3.7)
static int ioErr = 0;
struct IoScope { IoScope() { errno = 0; } ~IoScope() { ioErr = errno; } };
static bool badFd(u32 fd, SrcLoc l, const string& what) { outStr(1, strf("WARNING: %s: invalid %s (0x%x) given to %s.\n", locStr(l).c_str(), what[0] == '$' && what.back() == ')' && !(fd >> 31) ? "MCD" : "file descriptor", fd, what.c_str())); errno = EBADF; return false; }
static FILE* useFd(u32 fd, SrcLoc l, const string& n) { FILE* p = fd >> 31 ? fdFile(fd) : nullptr; if (!p) badFd(fd, l, n); return p; }   // 함수에 준 fd
static bool fdOk(u32 fd, SrcLoc l, const string& n) { if (fd >> 31) return fdFile(fd) || badFd(fd, l, n + "()"); for (int i = 0; i < 31; i++) if (fd >> i & 1 && !fdFile(1u << i)) return badFd(fd, l, n + "()"); return true; }   // task에 준 fd나 MCD
void outStr(u32 fd, const string& s) { initFds(); if (fd >> 31) { FILE* f = fdFile(fd); if (f) { if (f == stderr) fflush(stdout); fwrite(s.data(), 1, s.size(), f); } return; } for (int i = 0; i < 31; i++) if (fd >> i & 1 && mcds[i]) fwrite(s.data(), 1, s.size(), mcds[i]); }
u32 fdOpen(const string& n, const string* mode) {
  initFds(); if (!mode) { FILE* f = fopen(n.c_str(), "w"); if (!f) return 0; for (int i = 1; i < 31; i++) if (!mcds[i]) { mcds[i] = f; return 1u << i; } fclose(f); return 0; }
  string m = *mode; struct stat st; if (m[0] == 'r' && !stat(n.c_str(), &st) && S_ISDIR(st.st_mode)) { errno = EISDIR; return 0; } FILE* f = fopen(n.c_str(), m.c_str()); if (!f) return 0; for (u32 i = 3; i < 64; i++) if (!fds[i]) { fds[i] = f; return i | 0x80000000u; } fclose(f); return 0;
}
void fdClose(u32 fd) { initFds(); if (fd >> 31) { u32 k = fd & 0x7fffffff; if (k >= 3 && k < 64 && fds[k]) { fclose(fds[k]); fds[k] = nullptr; } return; } for (int i = 1; i < 31; i++) if (fd >> i & 1 && mcds[i]) { fclose(mcds[i]); mcds[i] = nullptr; } }
void flushAll() { fflush(nullptr); }
void rtFatal(const char* fmt, ...) { char b[2048]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); flushAll(); fprintf(stderr, "FATAL: %s\n", b); vcdClose(); flushAll(); _exit(1); }
void rtError(SrcLoc l, const char* fmt, ...) { char b[2048]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); outStr(1, "ERROR: " + locStr(l) + ": " + b + "\n"); if (!sim.exitCode) sim.exitCode = 1; }
void rtWarn(SrcLoc l, const char* fmt, ...) { if (diag.noWarn) return; char b[2048]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); outStr(1, "WARNING: " + locStr(l) + ": " + b + "\n"); }
u64 scaleDelay(const Value& v, bool sg, Scope* sc) {
  int u = sc ? sc->unitExp : sim.prec, p = sc ? sc->precExp : sim.prec; static const u64 P[20] = {1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000, 10000000000ull, 100000000000ull, 1000000000000ull, 10000000000000ull, 100000000000000ull, 1000000000000000ull, 10000000000000000ull, 100000000000000000ull, 1000000000000000000ull, 10000000000000000000ull}; auto pw = [&](int k) { return P[k < 0 ? 0 : k > 19 ? 19 : k]; };
  if (v.k == VK::Real) { if (!(v.r > 0)) return v.r < 0 ? (u64)-(i64)std::min(9e18, std::floor(-v.r * (double)pw(u - p) + 0.5)) * pw(p - sim.prec) : 0; double t = std::floor(v.r * (double)pw(u - p) + 0.5); return (u64)t * pw(p - sim.prec); } if (v.hasX()) return 0; return (u64)v.toI64(sg) * pw(u - sim.prec);
}

// ---------------------------------------------------------------- 난수
int gRandSeed = 0;
static double uniform(int* seed, int start, int end) { if (*seed == 0) *seed = 259341593; double a = start, b = end; if (start >= end) { a = 0; b = 2147483647.0; } u32 s = 69069u * (u32)*seed + 1; *seed = (int)s; u32 k = (s >> 9) | 0x3f800000; float f; memcpy(&f, &k, 4); double c = f; c += c * 0.00000011920928955078125; return (b - a) * (c - 1.0) + a; }
static int uni(int* seed, int st, int en) { double r; int i; if (st >= en) return st; if (en != INT32_MAX) { en++; r = uniform(seed, st, en); i = r >= 0 ? (int)r : (int)(r - 1); if (i < st) i = st; if (i >= en) i = en - 1; } else if (st != INT32_MIN) { st--; r = uniform(seed, st, en) + 1.0; i = r >= 0 ? (int)r : (int)(r - 1); if (i <= st) i = st + 1; if (i > en) i = en; } else { r = (uniform(seed, st, en) + 2147483648.0) / 4294967295.0; r = r * 4294967296.0 - 2147483648.0; i = r >= 0 ? (int)r : (int)(r - 1); } return i; }
int lrmRandom(int* seed) { return uni(seed, INT32_MIN, INT32_MAX); }
static double normalD(int* s, double mean, double dev) { double q = 1, a = 0, b; while (q >= 1 || q == 0) { a = uniform(s, -1, 1); b = uniform(s, -1, 1); q = a * a + b * b; } return a * std::sqrt(-2.0 * std::log(q) / q) * dev + mean; }
static double expoD(int* s, double mean) { double n = uniform(s, 0, 1); return n != 0 ? -std::log(n) * mean : 0; }
static double chiD(int* s, int deg) { double x = 0; if (deg % 2) { x = normalD(s, 0, 1); x *= x; } for (int k = 2; k <= deg; k += 2) x += 2 * expoD(s, 1); return x; }
int distRandom(int* s, const string& n, int a, int b) {
  auto rnd = [](double r) { return r >= 0 ? (int)(r + 0.5) : -(int)(-r + 0.5); };
  if (n == "$dist_uniform") return uni(s, a, b); if (n == "$dist_normal") return rnd(normalD(s, a, b)); if (n == "$dist_exponential") return a > 0 ? rnd(expoD(s, a)) : 0;
  if (n == "$dist_poisson") { if (a <= 0) return 0; int k = 0; double p = std::exp(-(double)a), q = uniform(s, 0, 1); while (p < q) { k++; q *= uniform(s, 0, 1); } return k; }
  if (n == "$dist_chi_square") return a > 0 ? rnd(chiD(s, a)) : 0; if (n == "$dist_t") { if (a <= 0) return 0; double c = chiD(s, a), r = std::sqrt(c / a); return rnd(normalD(s, 0, 1) / r); }
  if (n == "$dist_erlang") { if (a <= 0) return 0; double x = 1; for (int i = 0; i < a; i++) x *= uniform(s, 0, 1); return rnd(-(double)b * std::log(x) / a); } return 0;
}
static u64 mix(u64 x) { x += 0x9e3779b97f4a7c15ull; x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull; x = (x ^ (x >> 27)) * 0x94d049bb133111ebull; return x ^ (x >> 31); }
static u64 rootRng = 0;
u64* curRng() { Thread* t = sim.cur; if (!t) { if (!rootRng) rootRng = mix(opt.seed + 12345); return &rootRng; } if (!t->rngInit) { t->rngInit = true; if (t->parent) { Thread* c = sim.cur; sim.cur = t->parent; u64* p = curRng(); sim.cur = c; *p += 0x9e3779b97f4a7c15ull; t->rng = mix(*p ^ 0x5555); } else { static u64 n = 0; t->rng = mix(opt.seed + 777 + ++n * 1000003); } } return &t->rng; }
u64 seedRng(u32 seed) { return mix((u64)seed ^ 0x51ed2701a3b4c5d6ull); }
string rngText(u64 r) { return strf("%016llx", (unsigned long long)r); }
bool rngFrom(const string& s, u64& r) { char* e; if (s.size() != 16) return false; r = strtoull(s.c_str(), &e, 16); return !*e; }
u32 rngNext(u64* r) { *r += 0x9e3779b97f4a7c15ull; return (u32)(mix(*r) >> 32); }
u32 rtRandom() { return rngNext(curRng()); }
u64 rngFork() { u64* r = curRng(); *r += 0x9e3779b97f4a7c15ull; return mix(*r ^ 0x0b1ec7); }

// ---------------------------------------------------------------- 결과를 변수에 저장
static void storeAs(Lx* l, const Type* t, Frame* f, Value v, bool vsg = false) {
  Loc L; l->loc(f, L); if (!L.v) return; if (t->k == Type::Str) { if (v.k == VK::Int) { string s; for (i64 p = ((i64)v.w - 1) / 8 * 8; p >= 0; p -= 8) { int c = 0; for (int j = 0; j < 8 && p + j < (i64)v.w; j++) c |= (int)wv::bit(v.words(), v.w, (u32)(p + j)).a << j; if (c) s += (char)c; } v = Value::mkStr(s); } storeVal(L, std::move(v)); return; }
  if (t->isReal()) { if (v.k == VK::Int) v = Value::mkReal(wv::toReal(v.words(), v.w, vsg)); storeVal(L, std::move(v)); return; } if (!t->bits()) { storeVal(L, std::move(v)); return; }
  u64* d = WTMP(t->w); if (v.k == VK::Str) { const string& s = v.str(); wv::zero(d, t->w); for (size_t i = 0; i < s.size(); i++) { size_t b = (s.size() - 1 - i) * 8; if (b < t->w) d[b / 64] |= (u64)(u8)s[i] << (b % 64); } d[nW(t->w) - 1] &= topMask(t->w); } else if (v.k == VK::Real) wv::fromReal(d, t->w, v.r); else if (v.k == VK::Int) wv::resize(d, t->w, v.words(), v.w, vsg); else return;
  if (!t->four) { u32 n = nW(t->w); for (u32 i = 0; i < n; i++) { d[i] &= ~d[n + i]; d[n + i] = 0; } } storeInt(L, d, t->w);
}
struct OutA { Lx* l = nullptr; Type* t = nullptr; };
static OutA outA(Elab* E, BX* b) { if (b->op == BO::Concat || b->op == BO::Agg || b->op == BO::Stream || b->op == BO::Slice) { E->err(b->loc, "this argument must be a simple variable"); throw CompileError{}; } CodeGen g{}; E->checkLhs(b, false, g, b->loc); return {E->lowerL(b), b->ty}; }

// ---------------------------------------------------------------- scanf
struct ScanSrc { FILE* f = nullptr; const string* s = nullptr; size_t p = 0; int get() { if (f) return fgetc(f); return p < s->size() ? (u8)(*s)[p++] : -1; } void unget(int c) { if (c < 0) return; if (f) ungetc(c, f); else p--; } };
static int scanRun(ScanSrc& in, const string& fs, const vector<OutA>& out, Frame* fr, Scope* sc, SrcLoc loc, const string& name) {
  int n = 0; size_t k = 0; bool any = false; auto skip = [&] { int c; while ((c = in.get()) >= 0 && isspace(c)) {} in.unget(c); return c; };
  for (size_t p = 0; p < fs.size(); p++) {
    if (isspace((u8)fs[p])) { skip(); continue; } if (fs[p] != '%') { int c = in.get(); if (c != (u8)fs[p]) { in.unget(c); return c < 0 && !any ? -1 : n; } any = true; continue; }
    p++; bool sup = false; if (p < fs.size() && fs[p] == '*') { sup = true; p++; } u64 fw = 0; while (p < fs.size() && isdigit((u8)fs[p])) fw = std::min<u64>(fw * 10 + (u64)(fs[p++] - '0'), UINT32_MAX); if (p >= fs.size()) return n; char c = (char)tolower(fs[p]); bool hasW = fw != 0; int w = hasW ? (int)std::min<u64>(fw, INT32_MAX) : INT32_MAX; if (c == '%') { int q = in.get(); if (q != '%') { in.unget(q); return n; } continue; }
    if (c == 'm') { if (!sup && k < out.size()) { storeAs(out[k].l, out[k].t, fr, Value::mkStr(hierName(sc))); k++; n++; } continue; }
    if (c != 'c' && c != 'u' && c != 'z') if (skip() < 0) return any || n ? n : -1; string t; int q; auto take = [&](const char* set) { while (w > 0 && (q = in.get()) >= 0) { if (!strchr(set, q) || !q) { in.unget(q); break; } t += (char)q; w--; } };
    auto put = [&](Value v, bool sg) { any = true; if (sup) return; if (k < out.size()) storeAs(out[k].l, out[k].t, fr, std::move(v), sg); k++; n++; };
    switch (c) {
      case 'd': { q = in.get(); if (q == '+' || q == '-') { t += (char)q; w--; } else in.unget(q); size_t b = t.size(); q = in.get(); in.unget(q); if (q >= 0 && strchr("xXzZ?", q)) { in.get(); Value v = tolower(q) == 'z' ? Value::mkZ(64) : Value::mkX(64); put(v, true); break; } if (q != '_') take("0123456789_"); if (t.size() == b) { return n || any ? n : in.get() < 0 ? -1 : 0; } string d; bool neg = false; for (char ch : t) if (ch == '-') neg = true; else if (isdigit((u8)ch)) d += ch; u32 bw = (u32)d.size() * 4 + 8; if (bw < 64) bw = 64; vector<u64> v(nW(bw) * 2), z(nW(bw) * 2); wv::fromDec(v.data(), bw, d.c_str(), d.size()); if (neg) { wv::neg(z.data(), v.data(), bw); v = z; } put(Value::mkWide(bw, v.data()), true); break; }
      case 'h': case 'x': case 'o': case 'b': { q = in.get(); in.unget(q); if (q == '_') return n; take(c == 'b' ? "01xXzZ?_" : c == 'o' ? "01234567xXzZ?_" : "0123456789abcdefABCDEFxXzZ?_"); if (t.empty()) return n; for (char& ch : t) if (ch == '?') ch = 'x'; int bits = c == 'b' ? 1 : c == 'o' ? 3 : 4; u32 bw = (u32)std::max<size_t>(64, t.size() * (size_t)bits); vector<u64> v(nW(bw) * 2); parseBased(t, c == 'x' ? 'h' : c, bw, false, v.data()); put(Value::mkWide(bw, v.data()), false); break; }
      case 'f': case 'e': case 'g': case 't': {   // [부호] 숫자 [. 숫자] [e [부호] 숫자]
        auto one = [&](const char* set) { if (w <= 0 || (q = in.get()) < 0) return false; if (!q || !strchr(set, q)) { in.unget(q); return false; } t += (char)q; w--; return true; }; auto digs = [&] { size_t b = t.size(); while (one("0123456789")) {} return t.size() > b; };
        one("+-"); bool m = digs(); if (one(".")) m = digs() || m; if (!m) return n; if (one("eE")) { one("+-"); if (!digs()) return n; }
        double d = strtod(t.c_str(), nullptr); if (c == 't') { double p = std::pow(10.0, tfPrec); d = std::round(d * p) / p; int e = tfUnit - (sc ? sc->unitExp : sim.prec); d = e >= 0 ? d * std::pow(10.0, e) : d / std::pow(10.0, -e); }
        put(Value::mkReal(d), false); break; }
      case 's': { while (w > 0 && (q = in.get()) >= 0) { if (isspace(q)) { in.unget(q); break; } t += (char)q; w--; } if (t.empty()) return n; put(Value::mkStr(t), false); break; }
      case 'c': { int cnt = hasW ? w : 1; while (cnt-- > 0 && (q = in.get()) >= 0) t += (char)q; if (t.empty()) return any ? n : -1; if (t.size() == 1) put(Value::mkInt(8, (u8)t[0]), false); else put(Value::mkStr(t), false); break; }
      case 'v': { int a = in.get(), b = in.get(), d = in.get(); (void)a; (void)b; put(d == '1' ? Value::mkInt(1, 1) : d == '0' ? Value::mkInt(1, 0) : tolower(d) == 'z' ? Value::mkZ(1) : Value::mkX(1), false); break; }
      case 'u': case 'z': {   // 폭을 주면 그 비트 수를 담는 32비트 묶음만 읽고 나머지는 0으로 채운다
        bool wide = !hasW; u64 bw = !wide ? fw : k < out.size() && !sup ? out[k].t->w : 32, words = (bw + 31) / 32, got = 0; u32 el = c == 'z' ? 2 : 1; vector<u64> v[2];   // 폭은 u32 끝까지 올 수 있다: 미리 잡지 않고 읽는 만큼만 늘린다
        for (u64 i = 0; i < words; i++) for (u32 h = 0; h < el; h++) { u32 x = 0; for (int j = 0; j < 4; j++, got++) { q = in.get(); if (q < 0) { if (got) outStr(1, strf("WARNING: %s: %s() only found %llu of %llu bytes needed by %%%c format code.\n", locStr(loc).c_str(), name.c_str(), (unsigned long long)got, (unsigned long long)(words * 4 * el), c)); return n ? n : -1; } x |= (u32)q << (j * 8); } if (i % 2 == 0) v[h].push_back(0); v[h].back() |= (u64)x << (i % 2 * 32); }
        if (words * 32 > UINT32_MAX) { outStr(1, strf("WARNING: %s: %s(): %%%c width %llu is too large; match failed.\n", locStr(loc).c_str(), name.c_str(), c, (unsigned long long)bw)); return n; }
        u32 rw = (u32)words * 32; v[1].resize(v[0].size()); v[0].insert(v[0].end(), v[1].begin(), v[1].end()); Value r = Value::mkWide(rw, v[0].data()); if (!wide && bw % 32) { u64* d = WTMP((u32)bw); wv::resize(d, (u32)bw, r.words(), r.w, false); r = Value::mkWide((u32)bw, d); } put(std::move(r), false); break; }
      default: return n; } }
  return n;
}

static bool plusInt(const string& s, char base, u32 w, Value& out) {   // $value$plusargs의 정수. 값 전체가 자릿수여야 하고, 아니면 x
  bool neg = s[0] == '-'; string t = s.substr(neg); out = Value::mkX(w); if (t.empty() || t[0] == '_') return false;
  if (base == 'd') { string d; for (char c : t) if (c != '_') d += c; if (d.size() == 1 || !isdigit((u8)d[0])) { bool x = d.find_first_not_of("xX") == string::npos, z = d.find_first_not_of("zZ") == string::npos; if (x || z) { if (z) out = Value::mkZ(w); return true; } } }
  vector<u64> v(nW(w) * 2), n(nW(w) * 2); if (!parseBased(t, base, w, true, v.data())) return false; if (neg) wv::neg(n.data(), v.data(), w); out = Value::mkWide(w, neg ? n.data() : v.data()); return true;
}

// ---------------------------------------------------------------- 메모리 파일
struct MemReq { SrcLoc loc; string name, fn, mem; bool hex, hasS, hasE, realS, realE; i64 s, e; };
static bool memName(const MemReq& q) {   // 파일 이름과 인자 검사
  string at = "WARNING: " + locStr(q.loc) + ": "; bool ok = !q.fn.empty(); if (!ok) outStr(1, at + q.name + "'s file name argument has an empty or undefined value.\n");
  for (char c : q.fn) if (!isprint((u8)c)) { string x; for (char d : q.fn) x += isprint((u8)d) ? string(1, d) : strf("\\%03o", (u8)d); outStr(1, at + q.name + "'s file name argument contains non-printable characters.\n" + string(at.size(), ' ') + "\"" + x + "\"\n"); ok = false; break; }
  if (q.realS) outStr(1, at + q.name + "'s third argument (start address) is a real value.\n"); if (q.realE) outStr(1, at + q.name + "'s fourth argument (finish address) is a real value.\n"); return ok;
}
static bool memRange(const MemReq& q, const Type* mt, i64 st, i64 en, i64 lo, i64 hi) {
  string m = q.mem + (mt->k == Type::Fixed ? strf("[%lld:%lld]", (long long)mt->l, (long long)mt->r) : ""); auto bad = [&](const char* w, i64 a) { outStr(1, strf("ERROR: %s: %s: %s address %lld is out of bounds for memory '%s'!\n", locStr(q.loc).c_str(), q.name.c_str(), w, (long long)a, m.c_str())); return false; };
  if (st < lo || st > hi) return bad("Start", st); if (en < lo || en > hi) return bad("Finish", en); return true;
}
static bool badText(const string& t, SrcLoc l, const string& what) {   // 빈 글자열이나 출력할 수 없는 글자
  string at = "WARNING: " + locStr(l) + ": "; if (t.empty()) { outStr(1, at + what + " has an empty or undefined value.\n"); return true; }
  for (char c : t) if (!isprint((u8)c)) { string x; for (char d : t) x += isprint((u8)d) ? string(1, d) : strf("\\%03o", (u8)d); outStr(1, at + what + " contains non-printable characters.\n" + string(at.size(), ' ') + "\"" + x + "\"\n"); return true; } return false;
}
static string memPath;   // $readmempath: 상대 경로 파일을 찾을 디렉터리들(':'로 구분)
static FILE* openMem(const string& fn) {
  FILE* fp = fopen(fn.c_str(), "r"); if (fp || fn[0] == '/') return fp;
  for (size_t p = 0; p < memPath.size();) { size_t q = std::min(memPath.find(':', p), memPath.size()); if (q > p) if ((fp = fopen((memPath.substr(p, q - p) + "/" + fn).c_str(), "r"))) return fp; p = q + 1; } return nullptr;
}
static void memRead(Frame* f, const MemReq& rq, Lx* mem, const Type* mt) {
  SrcLoc loc = rq.loc; const string &name = rq.name, &fn = rq.fn; bool hex = rq.hex, hasS = rq.hasS, hasE = rq.hasE; i64 s = rq.s, e = rq.e; if (!memName(rq)) return; Loc L; mem->loc(f, L); if (!L.v) return;
  bool fixed = mt->k == Type::Fixed; i64 lo = 0, hi = -1; if (fixed) { lo = std::min(mt->l, mt->r); hi = std::max(mt->l, mt->r); } else if (mt->k != Type::Assoc) hi = (i64)L.v->g->size() - 1; else hi = (i64)1 << 62; i64 st = hasS ? s : lo, en = hasE ? e : hi; if (fixed || hi >= 0 || hasS || hasE) if (!memRange(rq, mt, st, en, lo, hi)) return;
  FILE* fp = openMem(fn); if (!fp) { outStr(1, strf("ERROR: %s: %s: Unable to open %s for reading.\n", locStr(loc).c_str(), name.c_str(), fn.c_str())); return; }
  int step = st <= en ? 1 : -1; i64 a = st; bool jumped = false, full = false; const Type* leafT = mt->el; u32 sub = 1; while (leafT->k == Type::Fixed) { sub *= leafT->count(); leafT = leafT->el; } if (!leafT->bits()) { fclose(fp); return; } u32 subI = 0;
  auto put = [&](const string& t) -> bool {
    if (full || (step > 0 ? a > en : a < en)) { outStr(1, strf("WARNING: %s: %s(%s): Too many words in the file for the requested range [%lld:%lld].\n", locStr(loc).c_str(), name.c_str(), fn.c_str(), (long long)st, (long long)en)); return false; }
    u32 w = leafT->w; vector<u64> d(nW(w) * 2); if (!parseBased(t, hex ? 'h' : 'b', w, false, d.data())) { outStr(1, strf("ERROR: %s: %s(%s): Invalid input character: %c\n", locStr(loc).c_str(), name.c_str(), fn.c_str(), t[std::min(t.size() - 1, t.find_first_not_of(hex ? "0123456789abcdefABCDEFxXzZ_" : "01xXzZ_"))])); return false; } if (!leafT->four) for (u32 i = 0; i < nW(w); i++) { d[i] &= ~d[nW(w) + i]; d[nW(w) + i] = 0; }
    Loc q = L; q.part = false; q.w = w; if (fixed) { u32 pos = (u32)mt->pos(a); q.leaf += pos * mt->el->leaves + subI; Value* v = &L.v->g->v[pos]; const Type* t2 = mt->el; u32 r = subI; while (t2->k == Type::Fixed) { u32 n = t2->el->leaves; v = &v->g->v[r / n]; r %= n; t2 = t2->el; } q.v = v; } else if (mt->k == Type::Assoc) { AKey key = mkKey(Value::mkInt(mt->key ? mt->key->w : 32, (u64)a), mt->key); q.v = &L.v->g->m->emplace(key, defVal(mt->el)).first->second; q.dyn = true; } else { q.v = &L.v->g->at((size_t)a); q.dyn = true; }
    storeInt(q, d.data(), w); if (++subI == sub) { subI = 0; a += step; } return true; };
  int c; string t; bool ok = true, addr = false; u64 cnt = 0; auto end = [&] { if (t.empty() && !addr) return; if (addr) { i64 x = (i64)strtoull(t.c_str(), nullptr, 16); if ((hasS || hasE) ? (x < std::min(st, en) || x > std::max(st, en)) : (x < lo || x > hi)) { outStr(1, strf("ERROR: %s: %s(%s): address (0x%llx) is out of range [0x%llx:0x%llx]\n", locStr(loc).c_str(), name.c_str(), fn.c_str(), (unsigned long long)x, (unsigned long long)st, (unsigned long long)en)); ok = false; } a = x; subI = 0; jumped = true; full = false; } else { ok = put(t); cnt++; } t.clear(); addr = false; };
  while (ok && (c = fgetc(fp)) >= 0) {
    if (isspace(c)) { end(); continue; } if (c == '/') { int d = fgetc(fp); if (d == '/') { end(); while ((c = fgetc(fp)) >= 0 && c != '\n') {} continue; } if (d == '*') { end(); int p = 0; while ((c = fgetc(fp)) >= 0 && !(p == '*' && c == '/')) p = c; continue; } outStr(1, strf("ERROR: %s: %s(%s): Invalid input character: /\n", locStr(loc).c_str(), name.c_str(), fn.c_str())); ok = false; break; }
    if (c == '@') { end(); addr = true; continue; } t += (char)c; }
  if (ok) end(); fclose(fp); i64 want = std::abs(en - st) + 1; if (ok && !jumped && (i64)(cnt / sub) < want && fixed) outStr(1, strf("WARNING: %s: %s(%s): Not enough words in the file for the requested range [%lld:%lld].\n", locStr(loc).c_str(), name.c_str(), fn.c_str(), (long long)st, (long long)en)); if (!fixed) touch(L);
}
static void memWrite(Frame* f, const MemReq& rq, Ex* mem, const Type* mt) {
  if (!memName(rq)) return; Value tmp; const Value* v = mem->evp(f, tmp); bool hex = rq.hex; i64 lo = 0, hi = mt->k == Type::Assoc ? -1 : (i64)v->g->size() - 1; if (mt->k == Type::Fixed) { lo = std::min(mt->l, mt->r); hi = std::max(mt->l, mt->r); } i64 st = rq.hasS ? rq.s : lo, en = rq.hasE ? rq.e : hi; if (mt->k != Type::Assoc && (hi >= 0 || rq.hasS || rq.hasE) && !memRange(rq, mt, st, en, lo, hi)) return;
  FILE* fp = fopen(rq.fn.c_str(), "w"); if (!fp) { outStr(1, strf("ERROR: %s: %s: Unable to open %s for writing.\n", locStr(rq.loc).c_str(), rq.name.c_str(), rq.fn.c_str())); return; }
  std::function<void(const Value&, const Type*)> w = [&](const Value& x, const Type* t) { if (t->k == Type::Fixed) { for (auto& q : x.g->v) w(q, t->el); return; } string o = fmtBits(x, false, hex ? 'h' : 'b', -1, false, false); fprintf(fp, "%s\n", o.c_str()); };
  if (mt->k == Type::Assoc) { for (auto& kv : *v->g->m) { Value k = keyVal(kv.first, mt->key); fprintf(fp, "@%s\n", fmtBits(k, false, 'h', 0, true, false).c_str()); w(kv.second, mt->el); } fclose(fp); return; }
  if (hi < 0) { fclose(fp); return; } int step = st <= en ? 1 : -1; int k = 0; for (i64 a = st;; a += step, k++) { if (k % 16 == 0) fprintf(fp, "// 0x%08x\n", (u32)a); w(v->g->at((size_t)(mt->k == Type::Fixed ? mt->pos(a) : a)), mt->el); if (a == en) break; } fclose(fp);
}

// ---------------------------------------------------------------- $monitor
struct Monitor : Waiter { u32 fdv = 1; bool on = false; vector<FmtArg> a; char def; Scope* sc; SrcLoc loc; string name; Ex* fd = nullptr; bool dirty = false, reg = false; vector<Dep> deps; void fire() override; void later(); };
static Monitor* curMon = nullptr; static bool monOn = true;
static vector<Monitor*> fileMons;   // $fmonitor: (호출 자리, fd)마다 하나
static void monClose(u32 fd) { for (auto* m : fileMons) if (m->on && (m->fdv == fd || (!((fd | m->fdv) >> 31) && (m->fdv & fd)))) m->on = false; }   // 닫은 파일의 $fmonitor는 취소된다 (21.3.1)
void Monitor::fire() { if (fd ? on : (this == curMon && monOn)) later(); }
void Monitor::later() {   // 처음 바뀐 때에 예약해 $strobe와의 순서를 지킨다
  if (dirty) return; dirty = true; sim.postponed.push_back([this] { dirty = false; if (fd ? !on : this != curMon) return; string s = formatArgs(a, 0, def, nullptr, sc, loc, name.c_str(), false) + "\n"; outStr(fdv, s); });
}

// ---------------------------------------------------------------- task 만들기
static const std::unordered_set<string> ignored = {"$assertoff", "$asserton", "$assertkill", "$assertcontrol", "$assertpasson", "$assertpassoff", "$assertfailon", "$assertfailoff", "$assertnonvacuouson", "$assertvacuousoff", "$dumplimit", "$dumpflush", "$set_coverage_db_name", "$load_coverage_db", "$dumpports", "$dumpportson", "$dumpportsoff", "$dumpportsall", "$dumpportslimit", "$dumpportsflush", "$fsdbDumpfile", "$fsdbDumpvars", "$vcdpluson", "$log", "$nolog", "$key", "$nokey", "$showvariables", "$showscopes", "$reset"};
static char baseOf(const string& n, const char* stem) { size_t k = strlen(stem); if (n.size() == k) return 'd'; char c = n[k]; return n.size() == k + 1 && (c == 'b' || c == 'h' || c == 'o') ? c : 0; }
void Elab::sysTask(CodeGen& g, Expr* e) {
  if ((*e->name)[1] == '_') { vector<BX*> k; if (preludeType(*e->name, k, g.sc)) { stdTask(g, e); return; } }
  const string n = *e->name; SrcLoc l = e->loc; Scope* s = g.sc; vector<Expr*> av = e->a; if (av.size() == 1 && !av[0]) av.clear(); size_t na = av.size();
  auto put = [&](std::function<int(Frame*, Thread*)> fn) { auto* t = new FnTask; t->loc = l; t->sc = s; t->fn = std::move(fn); emit(g, Op::Sys, l).p = t; };
  auto need = [&](size_t lo, size_t hi) { if (na < lo || na > hi) { err(l, "%s: wrong number of arguments", n.c_str()); throw CompileError{}; } }; auto B = [&](size_t i) -> BX* { if (!av[i]) { err(l, "%s: argument %zu is missing", n.c_str(), i + 1); throw CompileError{}; } return bind(av[i], s); };
  auto str = [&](size_t i) { BX* b = B(i); if (!b->ty->bits() && b->ty->k != Type::Str) { err(l, "%s: argument %zu must be a string", n.c_str(), i + 1); throw CompileError{}; } if (g.log) g.log->push_back(b); return lower(conv(b, tyString, l)); };
  auto fmt = [&](size_t i0) { vector<FmtArg> v; for (size_t i = i0; i < na; i++) { BX* b = av[i] ? bind(av[i], s) : nullptr; v.push_back(mkArg(this, b)); if (g.log && b && b->op != BO::ScopeR) g.log->push_back(b); } return v; }; auto num = [&](size_t i) { BX* b = B(i); if (b->ty->isReal()) b = conv(b, tyInteger, l); if (!b->ty->bits()) { err(l, "%s: argument %zu must be a number", n.c_str(), i + 1); throw CompileError{}; } if (g.log) g.log->push_back(b); return lower(conv(b, tyInteger, l)); };
  char c;
  for (int f = 0; f < 2; f++) {   // $display $write $fdisplay $fwrite
    for (bool nl : {true, false}) if (string stem = string(f ? "$f" : "$") + (nl ? "display" : "write"); n.rfind(stem, 0) == 0 && (c = baseOf(n, stem.c_str()))) {
      Ex* fd = nullptr; if (f) { need(1, 100000); fd = num(0); } auto v = fmt(f); if (!f) put([=](Frame* fr, Thread*) { string o = formatArgs(v, 0, c, fr, s, l, n.c_str(), false); if (nl) o += '\n'; outStr(1, o); return 0; });
      else put([=](Frame* fr, Thread*) { IoScope io; u32 d = (u32)fd->ev(fr).a; if (!fdOk(d, l, n)) return 0; string o = formatArgs(v, 0, c, fr, s, l, n.c_str(), false); if (nl) o += '\n'; outStr(d, o); return 0; });
      return; } }
  for (int f = 0; f < 2; f++) if (string stem = f ? "$fstrobe" : "$strobe"; n.rfind(stem, 0) == 0 && (c = baseOf(n, stem.c_str()))) {
    Ex* fd = nullptr; if (f) { need(1, 100000); fd = num(0); } auto v = fmt(f); put([=](Frame* fr, Thread*) { u32 d = 1; if (fd) { IoScope io; d = (u32)fd->ev(fr).a; if (!fdOk(d, l, n)) return 0; } retain(fr); sim.postponed.push_back([=] { outStr(d, formatArgs(v, 0, c, fr, s, l, n.c_str(), false) + "\n"); release(fr); }); return 0; }); return; }
  for (int f = 0; f < 2; f++) if (string stem = f ? "$fmonitor" : "$monitor"; n.rfind(stem, 0) == 0 && (c = baseOf(n, stem.c_str()))) {
    auto* m = new Monitor; if (f) { need(1, 100000); m->fd = num(0); } m->a = fmt(f); m->def = c; m->sc = s; m->loc = l; m->name = n; for (auto& a : m->a) if (a.b && a.e) { deps(a.b, m->deps); if (usesFrame(a.b)) { err(l, "automatic variables cannot be used in %s", n.c_str()); throw CompileError{}; } }
    put([=](Frame* fr, Thread*) { if (f) { IoScope io; u32 d = (u32)m->fd->ev(fr).a; if (!fdOk(d, l, n)) return 0; Monitor* q = nullptr; for (auto* x : fileMons) if (x->loc.seq == l.seq && x->sc == s && x->fdv == d && x->def == c) q = x; if (!q) { q = new Monitor(*m); q->fdv = d; fileMons.push_back(q); if (!q->reg) { q->reg = true; for (auto& x : q->deps) if (x.sig) addDep(x, q); } } q->on = true; q->later(); return 0; } if (!m->reg) { m->reg = true; for (auto& d : m->deps) if (d.sig) addDep(d, m); } if (!f) curMon = m; m->later(); return 0; }); return; }
  if (n == "$monitoron" || n == "$monitoroff") { need(0, 0); bool on = n == "$monitoron"; put([=](Frame*, Thread*) { monOn = on; if (curMon && on) curMon->later(); return 0; }); return; }
  if (n == "$finish" || n == "$stop" || n == "$exit") {
    need(0, 1); Ex* a = na ? num(0) : nullptr; put([=](Frame* fr, Thread* t) { if (n == "$exit") { (void)t; programExit(s); return sim.finished ? 3 : 0; } int k = a ? (int)a->ev(fr).a : 1; if (k) outStr(1, strf("%s: %s called at %llu (%s)\n", locStr(l).c_str(), n.c_str(), (unsigned long long)sim.now, precStr(sim.prec).c_str())); sim.finish(0); return 3; }); return; }
  if (n == "$fatal" || n == "$error" || n == "$warning" || n == "$info") {
    bool fat = n == "$fatal"; Ex* fc = nullptr; size_t i0 = 0; if (fat && na) { BX* b = B(0); if (b->ty->bits() && !isStrLit(b)) { fc = lower(conv(b, tyInteger, l)); i0 = 1; } } auto v = fmt(i0); string k = fat ? "FATAL" : n == "$error" ? "ERROR" : n == "$warning" ? "WARNING" : "INFO"; (void)fc;
    put([=](Frame* fr, Thread*) { string o = k + ": " + locStr(l) + ": " + formatArgs(v, 0, 'd', fr, s, l, n.c_str(), false) + "\n" + string(k.size() + 2, ' ') + strf("Time: %llu  Scope: ", (unsigned long long)sim.now) + hierName(s) + "\n"; outStr(1, o); if (fat) { sim.finish(1); return 3; } if (k == "ERROR") sim.errors++; return 0; }); return; }
  if (n == "$readmemh" || n == "$readmemb" || n == "$writememh" || n == "$writememb") {
    need(2, 4); bool hex = n.back() == 'h', rd = n[1] == 'r'; Ex* fn = str(0); BX* m = B(1); if (!m->ty->array()) { err(l, "%s: the second argument must be a memory", n.c_str()); throw CompileError{}; } Type* mt = m->ty; Ex *a = na > 2 && av[2] ? num(2) : nullptr, *b = na > 3 && av[3] ? num(3) : nullptr; Lx* lx = nullptr; Ex* mx = nullptr; if (rd) { checkLhs(m, false, g, l); lx = lowerL(m); } else mx = lower(m);
    MemReq q{l, n, "", "", hex, a != nullptr, b != nullptr, a && B(2)->ty->isReal(), b && B(3)->ty->isReal(), 0, 0}; BX* rt = m; while (!rt->sym && !rt->k.empty()) rt = rt->k[0]; if (rt->sym) q.mem = (rt->sym->sc ? hierName(rt->sym->sc) + "." : "") + *rt->sym->name;
    put([=](Frame* fr, Thread*) { Value t; MemReq r = q; r.fn = fn->evp(fr, t)->str(); r.s = a ? (i32)a->ev(fr).a : 0; r.e = b ? (i32)b->ev(fr).a : 0; if (rd) memRead(fr, r, lx, mt); else memWrite(fr, r, mx, mt); return 0; }); return; }
  if (n == "$readmempath") { need(1, 1); Ex* p = str(0); put([=](Frame* fr, Thread*) { Value t; string d = p->evp(fr, t)->str(); if (badText(d, l, n + "'s argument")) return 0; memPath = d; for (size_t i = 0; i < d.size();) { size_t j = std::min(d.find(':', i), d.size()); string x = d.substr(i, j - i); struct stat st; if (!x.empty() && (stat(x.c_str(), &st) || !S_ISDIR(st.st_mode))) outStr(1, strf("WARNING: %s: %s %s \"%s\"!\n", locStr(l).c_str(), n.c_str(), stat(x.c_str(), &st) ? "could not find directory" : "given a none directory", x.c_str())); i = j + 1; } return 0; }); return; }
  if (n == "$timeformat") {
    if (na != 0) need(4, 4); if (!na) { put([](Frame*, Thread*) { tfReset(); return 0; }); return; } Ex *a = num(0), *b = num(1), *d = str(2), *w = num(3); put([=](Frame* fr, Thread*) { int u = (i32)a->ev(fr).a, p = (i32)b->ev(fr).a; if (u < -18 || u > 3 || p < 0 || p > 4096) { rtWarn(l, "$timeformat: invalid argument"); return 0; } tfUnit = u; tfPrec = p; Value t; tfSuffix = d->evp(fr, t)->str(); tfWidth = (i32)w->ev(fr).a; return 0; }); return; }
  if (n == "$printtimescale") {
    need(0, 1); Scope* q = s->modScope(); while (q->k == Scope::Class) q = q->lex->modScope(); string nm = hierName(q) + (q->k == Scope::Package ? "::" : "");
    if (na) {
      Expr* x = av[0]; vector<Expr*> ix; while (x->k == EK::Index && x->a.size() == 2) { ix.insert(ix.begin(), x->a[1]); x = x->a[0]; } BX* b = nameRef(x, s); Symbol* y = b->sym; if (b->op == BO::Func && b->fn && b->fn->scope) { q = b->fn->scope; nm = hierName(q) + "." + *b->fn->name; } else if (b->op == BO::ScopeR && b->sc) { q = b->sc; nm = hierName(q) + (q->k == Scope::Package ? "::" : ""); } else if (y && y->sc) { q = y->sc; nm = hierName(q) + "." + *y->name; } else { err(l, "$printtimescale: a hierarchical name is expected"); throw CompileError{}; }
      const Type* t = b->ty; for (Expr* i : ix) { i64 v = constInt(i, s); nm += t && t->bits() ? strf("[%lld:%lld]", (long long)v, (long long)v) : strf("[%lld]", (long long)v); if (t) t = t->el; } q = q->modScope(); }
    put([=](Frame*, Thread*) { outStr(1, "Time scale of (" + nm + ") is " + precStr(q->unitExp) + " / " + precStr(q->precExp) + "\n"); return 0; }); return; }
  if (n == "$sformat" || (n.rfind("$swrite", 0) == 0 && (c = baseOf(n, "$swrite")))) {
    need(1, 100000); bool sf = n == "$sformat"; char d = sf ? 'd' : c; BX* lv = B(0); checkLhs(lv, false, g, l); if (!lv->ty->bits() && lv->ty->k != Type::Str) { err(l, "%s: the first argument must be a string or a vector", n.c_str()); throw CompileError{}; } auto v = fmt(1); auto* h = new HoldEx; put([=](Frame* fr, Thread*) { h->v = Value::mkStr(formatArgs(v, 0, d, fr, s, l, n.c_str(), sf)); return 0; }); BX* hv = mk(BO::LhsVal, tyString, l); hv->aux = h; assignBX(g, lv, conv(hv, lv->ty, l, true), l); return; }
  if (n == "$fclose") { need(1, 1); Ex* a = num(0); put([=](Frame* fr, Thread*) { IoScope io; u32 d = (u32)a->ev(fr).a; if (!fdOk(d, l, n)) return 0; monClose(d); fdClose(d); if (d >> 31 ? (d & 0x7fffffff) < 3 : d & 1) { static const char* N[] = {"STDIN", "STDOUT", "STDERR"}; outStr(1, strf("WARNING: %s: could not close %s %s (0x%x) in %s().\n", locStr(l).c_str(), d >> 31 ? "file descriptor" : "MCD", d >> 31 ? N[d & 3] : "STDOUT", d >> 31 ? d : 1, n.c_str())); } return 0; }); return; }
  if (n == "$fflush") { need(0, 1); Ex* a = na ? num(0) : nullptr; put([=](Frame* fr, Thread*) { IoScope io; if (!a) { flushAll(); return 0; } u32 d = (u32)a->ev(fr).a; if (!fdOk(d, l, n)) return 0; if (d >> 31) fflush(fdFile(d)); else for (int i = 0; i < 31; i++) if (d >> i & 1) fflush(fdFile(1u << i)); return 0; }); return; }
  if (n == "$dumpfile") { need(0, 1); Ex* a = na ? str(0) : nullptr; put([=](Frame* fr, Thread*) { Value t; vcdFile(a ? a->evp(fr, t)->str() : opt.dumpfile); return 0; }); return; }
  if (n == "$dumpvars") { Ex* lev = na && av[0] ? num(0) : nullptr; struct A { Scope* sc = nullptr; Symbol* sym = nullptr; Lx* lx = nullptr; const Type* t = nullptr; vector<Ex*> ix; }; vector<A> v;
    for (size_t i = 1; i < na; i++) { BX* b = nameRef(av[i], s); A a; BX* r = b; bool ok = b->op == BO::ScopeR ? b->sc != nullptr : true; if (b->op == BO::ScopeR) a.sc = b->sc; else { while (r->op == BO::Elem && r->k[0]->ty->k == Type::Fixed) { a.ix.insert(a.ix.begin(), lower(conv(r->k[1], tyInteger, l))); r = r->k[0]; } ok = r->op == BO::Sig && r->sym; a.sym = r->sym; if (ok && r != b) { a.lx = lowerL(b); a.t = b->ty; } }
      if (!ok) { err(l, "$dumpvars: argument %zu must be a scope or a variable", i + 1); throw CompileError{}; } v.push_back(a); }
    put([=](Frame* fr, Thread*) { vector<VcdItem> items; for (auto& a : v) { VcdItem q; q.sc = a.sc; q.sym = a.sym; if (a.lx) { Loc o; a.lx->loc(fr, o); if (!o.v) { rtWarn(l, "$dumpvars: array index is out of range"); continue; } q.sig = o.sig; q.v = o.v; q.t = a.t; q.name = *a.sym->name; for (Ex* e : a.ix) q.name += "[" + std::to_string((i32)e->ev(fr).a) + "]"; } items.push_back(q); } if (v.empty() || !items.empty()) vcdVars(items, lev ? (int)lev->ev(fr).a : 0); return 0; }); return; }
  if (n == "$dumpon" || n == "$dumpoff" || n == "$dumpall" || n == "$dumpflush") { int op = n == "$dumpon" ? 1 : n == "$dumpoff" ? 0 : n == "$dumpall" ? 2 : 3; put([=](Frame*, Thread*) { vcdCtl(op); return 0; }); return; }
  if (n == "$deposit") { need(2, 2); BX* lv = B(0); BX* r = assignConv(bind(av[1], s, lv->ty), lv->ty, l); Ex* x = lower(r); Lx* lx = lowerL(lv); put([=](Frame* fr, Thread*) { Loc L; lx->loc(fr, L); Value v; x->evv(fr, v); storeVal(L, std::move(v)); return 0; }); return; }
  if (n == "$srandom") { need(1, 1); Ex* a = num(0); put([=](Frame* fr, Thread*) { u64* r = curRng(); *r = mix((u32)a->ev(fr).a); return 0; }); return; }
  if (n.rfind("$q_", 0) == 0 && n != "$q_full") { qTask(g, e); return; }
  if (n == "$static_assert") { need(1, 100000); BX* b = bindC(av[0], s); if (!b->isConst || !b->cv.isTrue()) err(l, "$static_assert failed"); return; }
  if (n == "$sdf_annotate") { sdfAnnotate(g, e); return; }
  if (ignored.count(n)) { if (n[1] != 'a') warnAt(l, "%s is ignored", n.c_str()); return; }
  BX* b = bindSys(e, s); if (g.log) g.log->push_back(b); emit(g, Op::Eval, l).e = lower(b);
  if (!diag.noWarn && b->ty->k != Type::Void) fprintf(stderr, "%s: Warning: Calling system function %s() as a task.\n%s:          The functions return value will be ignored.\n", locStr(l).c_str(), n.c_str(), locStr(l).c_str());
}
string precStr(int e) { static const char* U[] = {"s", "ms", "us", "ns", "ps", "fs"}; if (e > 0) return string(e == 1 ? "10" : "100") + "s"; int k = (-e + 2) / 3; int m = k * 3 + e; return string(m == 0 ? "1" : m == 1 ? "10" : "100") + U[k > 5 ? 5 : k]; }

// 대기열 모형화 task ($q_*)
struct QM { bool lifo; size_t max; struct It { i64 job, inform; u64 t; }; std::deque<It> q; u64 arrivals = 0, firstT = 0, lastT = 0; size_t maxLen = 0; u64 minWait = ~0ull, sumWait = 0, waits = 0; }; static std::map<i64, QM> qms;
void Elab::qTask(CodeGen& g, Expr* e) {
  const string n = *e->name; SrcLoc l = e->loc; Scope* s = g.sc; if (e->a.size() != 4) { err(l, "%s: 4 arguments are expected", n.c_str()); throw CompileError{}; } auto num = [&](size_t i) { return lower(conv(bind(e->a[i], s), tyInteger, l)); }; auto out = [&](size_t i) { return outA(this, bind(e->a[i], s)); };
  Ex* id = num(0); OutA st = out(3); auto* t = new FnTask; t->loc = l; emit(g, Op::Sys, l).p = t; auto ret = [st](Frame* f, int v) { storeAs(st.l, st.t, f, Value::mkInt(32, (u64)v), true); };
  if (n == "$q_initialize") { Ex *ty = num(1), *mx = num(2); t->fn = [=](Frame* f, Thread*) { i64 q = (i32)id->ev(f).a, k = (i32)ty->ev(f).a, m = (i32)mx->ev(f).a; if (qms.count(q)) ret(f, 6); else if (k != 1 && k != 2) ret(f, 4); else if (m <= 0) ret(f, 5); else { qms[q] = QM{k == 2, (size_t)m, {}}; ret(f, 0); } return 0; }; return; }
  if (n == "$q_add") { Ex *j = num(1), *in = num(2); t->fn = [=](Frame* f, Thread*) { auto it = qms.find((i32)id->ev(f).a); if (it == qms.end()) { ret(f, 2); return 0; } QM& q = it->second; if (q.q.size() >= q.max) { ret(f, 1); return 0; } q.q.push_back({(i32)j->ev(f).a, (i32)in->ev(f).a, sim.now}); if (!q.arrivals++) q.firstT = sim.now; q.lastT = sim.now; q.maxLen = std::max(q.maxLen, q.q.size()); ret(f, 0); return 0; }; return; }
  if (n == "$q_remove") { OutA j = out(1), in = out(2); t->fn = [=](Frame* f, Thread*) { auto it = qms.find((i32)id->ev(f).a); if (it == qms.end()) { ret(f, 2); return 0; } QM& q = it->second; if (q.q.empty()) { ret(f, 3); return 0; } auto x = q.lifo ? q.q.back() : q.q.front(); if (q.lifo) q.q.pop_back(); else q.q.pop_front(); u64 w = sim.now - x.t; q.minWait = std::min(q.minWait, w); q.sumWait += w; q.waits++; storeAs(j.l, j.t, f, Value::mkInt(32, (u64)x.job), true); storeAs(in.l, in.t, f, Value::mkInt(32, (u64)x.inform), true); ret(f, 0); return 0; }; return; }
  if (n == "$q_exam") { Ex* c = num(1); OutA o = out(2); t->fn = [=](Frame* f, Thread*) { auto it = qms.find((i32)id->ev(f).a); if (it == qms.end()) { ret(f, 2); return 0; } QM& q = it->second; int k = (i32)c->ev(f).a; u64 v = 0; bool none = false; switch (k) { case 1: v = q.q.size(); break; case 2: none = q.arrivals < 2; if (!none) v = (q.lastT - q.firstT) / (q.arrivals - 1); break; case 3: v = q.maxLen; break; case 4: none = !q.waits; v = q.minWait; break; case 5: none = q.q.empty(); for (auto& x : q.q) v = std::max(v, sim.now - x.t); break; case 6: { none = !q.arrivals; u64 sum = q.sumWait; for (auto& x : q.q) sum += sim.now - x.t; v = none ? 0 : sum / q.arrivals; break; } default: ret(f, 4); return 0; }
    if (none) { storeAs(o.l, o.t, f, Value::mkX(64)); ret(f, 10); return 0; }   // 아직 값이 없는 통계는 x와 상태 10
    storeAs(o.l, o.t, f, Value::mkInt(64, v)); ret(f, 0); return 0; }; return; }
  err(l, "unknown system task '%s'", n.c_str()); throw CompileError{};
}

// ---------------------------------------------------------------- function 만들기
struct TimeEx : Ex { int k; Scope* sc; TimeEx(int q, Scope* s) : k(q), sc(s) {} u64 val() { int d = sc->unitExp - sim.prec; u64 m = 1; while (d-- > 0) m *= 10; return m == 1 ? sim.now : (sim.now + m / 2) / m; } V2 ev(Frame*) override { u64 v = k == 2 ? sim.now : val(); return {k == 1 ? v & 0xffffffff : v, 0}; } };
struct RTimeEx : RealEx { Scope* sc; RTimeEx(Scope* s) : sc(s) {} double evr(Frame*) override { return (double)sim.now / std::pow(10.0, sc->unitExp - sim.prec); } };
struct RFnEx : RealEx { std::function<double(Frame*)> fn; double evr(Frame* f) override { return fn(f); } };
struct IFnEx : Ex { std::function<V2(Frame*)> fn; V2 ev(Frame* f) override { return fn(f); } };
Ex* Elab::lowerSys(BX* b) {
  const string n = *b->name; auto& k = b->k; SrcLoc l = b->loc; Scope* s = b->sc; Type* t = b->ty; auto I = [&](std::function<V2(Frame*)> f) -> Ex* { auto* e = new IFnEx; e->fn = std::move(f); e->w = t->w; return e; }; auto R = [&](std::function<double(Frame*)> f) -> Ex* { auto* e = new RFnEx; e->fn = std::move(f); return e; }; auto V = [&](std::function<void(Frame*, Value&)> f) -> Ex* { auto* e = new FnEx; e->fn = std::move(f); e->w = t->w; return e; };
  auto L = [&](size_t i) { return lower(k[i]); }; auto i32v = [](Ex* e, Frame* f) { return (i32)e->ev(f).a; }; auto ri = [](i64 v) { return V2{(u64)v & 0xffffffff, 0}; };
  if (n == "$time" || n == "$stime" || n == "$simtime") return new TimeEx(n == "$stime" ? 1 : n == "$simtime" ? 2 : 0, s); if (n == "$realtime") return new RTimeEx(s);
  if (n == "$random") { if (k.empty()) return I([=](Frame*) { return ri(lrmRandom(&gRandSeed)); }); OutA o = outA(this, k[0]); Ex* e = lower(conv(k[0], tyInteger, l)); return I([=](Frame* f) { int sd = i32v(e, f); int r = lrmRandom(&sd); storeAs(o.l, o.t, f, Value::mkInt(32, (u32)sd), true); return ri(r); }); }
  if (opt.gen <= 2005 && (n == "$urandom" || n == "$urandom_range")) {   // Verilog-2005에는 스레드별 난수가 없으므로 $dist_uniform과 같은 식을 쓴다
    static int seed = 0; auto next = [](u32 lo, u32 hi) { return V2{(u32)((u32)uni(&seed, (int)(lo ^ 0x80000000u), (int)(hi ^ 0x80000000u)) ^ 0x80000000u), 0}; };
    if (n == "$urandom") { Ex* e = k.empty() ? nullptr : lower(conv(k[0], tyInteger, l)); return I([=](Frame* f) { if (e) seed = i32v(e, f); return next(0, ~0u); }); }
    Ex *a = lower(conv(k[0], tyBits(32, false, false), l)), *c = k.size() > 1 ? lower(conv(k[1], tyBits(32, false, false), l)) : nullptr; return I([=](Frame* f) { u32 x = (u32)a->ev(f).a, y = c ? (u32)c->ev(f).a : 0; return x < y ? next(x, y) : next(y, x); }); }
  if (n == "$urandom") { if (k.empty()) return I([](Frame*) { return V2{rtRandom(), 0}; }); Ex* e = lower(conv(k[0], tyInteger, l)); return I([=](Frame* f) { *curRng() = mix((u32)i32v(e, f)); return V2{rtRandom(), 0}; }); }
  if (n == "$urandom_range") { Ex *a = lower(conv(k[0], tyBits(32, false, false), l)), *c = k.size() > 1 ? lower(conv(k[1], tyBits(32, false, false), l)) : nullptr; return I([=](Frame* f) { u64 x = a->ev(f).a, y = c ? c->ev(f).a : 0; if (x < y) std::swap(x, y); u64 sp = x - y + 1; return V2{y + ((u64)rtRandom() * sp >> 32), 0}; }); }
  if (n.rfind("$dist_", 0) == 0) { OutA o = outA(this, k[0]); Ex *e = lower(conv(k[0], tyInteger, l)), *a = L(1), *c = k.size() > 2 ? L(2) : nullptr; return I([=](Frame* f) { int sd = i32v(e, f); int r = distRandom(&sd, n, i32v(a, f), c ? i32v(c, f) : 0); storeAs(o.l, o.t, f, Value::mkInt(32, (u32)sd), true); return ri(r); }); }
  if (n == "$bits") { Ex* e = L(0); Type* at = k[0]->ty; return I([=](Frame* f) { Value v; const Value* p = e->evp(f, v); Bits q; packBits(*p, at, q); return ri((i64)q.size()); }); }
  if (n == "$clog2") { Ex* e = L(0); u32 w = k[0]->ty->w; return V([=](Frame* f, Value& o) { u64* d = WTMP(w); e->evw(f, d); if (wv::hasX(d, w)) { o = Value::mkX(32); return; } u64* m = WTMP(w); u64* one = WTMP(w); wv::zero(one, w); one[0] = 1; if (wv::redOr(d, w) == 0) { o = Value::mkInt(32, 0); return; } wv::sub(m, d, one, w); int r = 0; for (int i = (int)nW(w) - 1; i >= 0; i--) if (m[i]) { r = i * 64 + 64 - __builtin_clzll(m[i]); break; } o = Value::mkInt(32, (u64)r); }); }
  if (n == "$countones" || n == "$onehot" || n == "$onehot0" || n == "$isunknown") { Ex* e = L(0); u32 w = k[0]->ty->w; int q = n == "$countones" ? 0 : n == "$onehot" ? 1 : n == "$onehot0" ? 2 : 3; return I([=](Frame* f) { u64* d = WTMP(w); e->evw(f, d); u32 m = nW(w); u64 c = 0; bool x = false; for (u32 i = 0; i < m; i++) { c += (u64)__builtin_popcountll(d[i] & ~d[m + i]); if (d[m + i]) x = true; } return V2{q == 0 ? c : q == 1 ? c == 1 : q == 2 ? c <= 1 : (u64)x, 0}; }); }
  if (n == "$countbits") { Ex* e = L(0); u32 w = k[0]->ty->w; vector<Ex*> cs; for (size_t i = 1; i < k.size(); i++) cs.push_back(L(i)); return I([=](Frame* f) { u64* d = WTMP(w); e->evw(f, d); bool on[4] = {}; for (Ex* c : cs) { V2 v = c->ev(f); on[v.a | v.b << 1] = true; } u64 c = 0; for (u32 i = 0; i < w; i++) { V2 q = wv::bit(d, w, i); c += on[q.a | q.b << 1]; } return V2{c, 0}; }); }
  if (n == "$rtoi") { Ex* e = L(0); return I([=](Frame* f) { double d = e->evr(f); if (!std::isfinite(d)) return V2{0xffffffff, 0xffffffff}; return ri((i64)(__int128)std::fmod(std::trunc(d), 18446744073709551616.0)); }); }
  if (n == "$realtobits") { Ex* e = L(0); return I([=](Frame* f) { double d = e->evr(f); u64 x; memcpy(&x, &d, 8); return V2{x, 0}; }); } if (n == "$shortrealtobits") { Ex* e = L(0); return I([=](Frame* f) { float d = (float)e->evr(f); u32 x; memcpy(&x, &d, 4); return V2{x, 0}; }); }
  if (n == "$bitstoreal") { Ex* e = L(0); return R([=](Frame* f) { V2 v = e->ev(f); u64 x = v.a & ~v.b; double d; memcpy(&d, &x, 8); return d; }); } if (n == "$bitstoshortreal") { Ex* e = L(0); return R([=](Frame* f) { V2 v = e->ev(f); u32 x = (u32)(v.a & ~v.b); float d; memcpy(&d, &x, 4); return (double)d; }); }
  static const std::map<string, double (*)(double)> m1 = {{"$ln", std::log}, {"$log10", std::log10}, {"$exp", std::exp}, {"$sqrt", std::sqrt}, {"$floor", std::floor}, {"$ceil", std::ceil}, {"$sin", std::sin}, {"$cos", std::cos}, {"$tan", std::tan}, {"$asin", std::asin}, {"$acos", std::acos}, {"$atan", std::atan}, {"$sinh", std::sinh}, {"$cosh", std::cosh}, {"$tanh", std::tanh}, {"$asinh", std::asinh}, {"$acosh", std::acosh}, {"$atanh", std::atanh}, {"$abs", std::fabs}};
  if (auto it = m1.find(n); it != m1.end()) { auto fn = it->second; Ex* e = L(0); return R([=](Frame* f) { return fn(e->evr(f)); }); }
  static const std::map<string, double (*)(double, double)> m2 = {{"$pow", std::pow}, {"$atan2", std::atan2}, {"$hypot", std::hypot}, {"$min", std::fmin}, {"$max", std::fmax}}; if (auto it = m2.find(n); it != m2.end()) { auto fn = it->second; Ex *e = L(0), *g = L(1); return R([=](Frame* f) { double x = e->evr(f); return fn(x, g->evr(f)); }); }
  if (n == "$left" || n == "$right" || n == "$low" || n == "$high" || n == "$increment" || n == "$size") {
    Ex* a = k[0]->op == BO::TypeR ? nullptr : L(0); Ex* d = L(1); Type* at = k[0]->ty; bool dsg = k[1]->ty->sg; u32 dw = k[1]->ty->w; return V([=, this](Frame* f, Value& o) {
      V2 dv = d->ev(f); if (dv.b) { o = Value::mkX(32); return; } i64 dn = dsg ? sext(dv.a, dw) : (i64)dv.a; Type* q; i64 nd = dimInfo(at, (int)dn, q); if (dn < 1 || dn > nd || !q) { o = Value::mkX(32); return; } i64 L = q->l, R = q->r; bool dyn = q->k == Type::Dyn || q->k == Type::Queue || q->k == Type::Str || q->k == Type::Assoc; if (!dyn && q->k != Type::Fixed && q->k != Type::PArray && !(q->k == Type::Int && !q->atom)) { L = q->w - 1; R = 0; }
      if (dyn) { Value t; const Value* p = a ? a->evp(f, t) : nullptr; i64 depth = dn; if (dn != 1 || !p) { (void)depth; o = Value::mkX(32); return; } if (q->k == Type::Assoc) { auto& m = *p->g->m; if (n == "$size") { o = Value::mkInt(32, m.size()); return; } if (n == "$increment") { o = Value::mkInt(32, (u64)-1); return; } if (m.empty()) { o = Value::mkX(32); return; } Value kv = keyVal(n == "$left" || n == "$low" ? m.begin()->first : m.rbegin()->first, q->key); o = Value::mkInt(32, kv.v2().a); return; } i64 sz = q->k == Type::Str ? (i64)p->str().size() : (i64)p->g->size(); L = 0; R = sz - 1; i64 r = n == "$left" || n == "$low" ? 0 : n == "$increment" ? -1 : n == "$size" ? sz : sz - 1; o = Value::mkInt(32, (u64)r); return; }
      i64 r = n == "$left" ? L : n == "$right" ? R : n == "$low" ? std::min(L, R) : n == "$high" ? std::max(L, R) : n == "$increment" ? (L >= R ? 1 : -1) : std::abs(L - R) + 1; o = Value::mkInt(32, (u64)r); }); }
  if (n == "$cast") { OutA o = outA(this, k[0]); BX* v = k[1]; Type *dt = k[0]->ty, *st = v->ty; if (dt->k == Type::Class) { Ex* e = lower(v); ClassType* dc = dt->cls; return I([=, this](Frame* f) { Value x; e->evv(f, x); if (x.o && (x.o->otype != OT_CLASS || !isSub(((ClassObj*)x.o)->cls, dc))) return V2{0, 0}; Loc q; o.l->loc(f, q); storeVal(q, std::move(x)); return V2{1, 0}; }); }
    Ex* e = lower(conv(v, dt, l, true)); bool en = dt->k == Type::Enum && st != dt; Ex* wide = en && st->bits() ? lower(v) : nullptr; u32 sw = st->w; bool ssg = st->sg; return I([=](Frame* f) { Value x; e->evv(f, x); if (en) { bool ok = false; for (auto& m : dt->en) if (wv::same(m.v.words(), x.words(), x.w)) ok = true; if (ok && wide && sw > dt->w) { Value w0; wide->evv(f, w0); u64* q = WTMP(sw); wv::resize(q, sw, x.words(), x.w, dt->sg && ssg); if (!wv::same(q, w0.words(), sw)) ok = false; } if (!ok) return V2{0, 0}; } Loc q; o.l->loc(f, q); storeVal(q, std::move(x)); return V2{1, 0}; }); }
  if (n == "$sformatf" || n == "$psprintf") { vector<FmtArg> a; for (BX* x : k) a.push_back(mkArg(this, x)); return V([=](Frame* f, Value& o) { o = Value::mkStr(formatArgs(a, 0, 'd', f, s, l, "$sformatf", true)); }); }
  if (n == "$fopen") { Ex *a = L(0), *m = k.size() > 1 ? L(1) : nullptr; return I([=](Frame* f) { IoScope io; Value x, y; string nm = a->evp(f, x)->str(); if (m) { string md = m->evp(f, y)->str(); return V2{fdOpen(nm, &md), 0}; } return V2{fdOpen(nm, nullptr), 0}; }); }
  if (n == "$feof" || n == "$fgetc" || n == "$ftell" || n == "$rewind") { Ex* a = L(0); return I([=](Frame* f) { IoScope io; FILE* p = useFd((u32)a->ev(f).a, l, n); if (!p) return ri(-1); if (n == "$feof") return ri(feof(p) ? 1 : 0); if (n == "$fgetc") return ri(fgetc(p)); if (n == "$ftell") return ri(ftell(p)); return ri(fseek(p, 0, SEEK_SET)); }); }
  if (n == "$ungetc" || n == "$fputc") { Ex *a = L(0), *c = L(1); return I([=](Frame* f) { IoScope io; int ch = i32v(a, f); FILE* p = useFd((u32)c->ev(f).a, l, n); return ri(!p ? -1 : n == "$fputc" ? (fputc(ch, p) < 0 ? -1 : 0) : ungetc(ch, p) < 0 ? -1 : 0); }); } if (n == "$fseek") { Ex *a = L(0), *o = lower(conv(k[1], tyInteger, l)), *w = L(2); return I([=](Frame* f) { IoScope io; FILE* p = useFd((u32)a->ev(f).a, l, n); int q = i32v(w, f), at = i32v(o, f); if (p && (q < 0 || q > 2)) { rtWarn(l, "$fseek's operation must be 0, 1 or 2 given %d.", q); errno = EINVAL; return ri(-1); } return ri(p ? fseek(p, at, q == 0 ? SEEK_SET : q == 1 ? SEEK_CUR : SEEK_END) : -1); }); }
  if (n == "$fgets") { OutA o = outA(this, k[0]); Ex* a = L(1); return I([=](Frame* f) { IoScope io; FILE* p = useFd((u32)a->ev(f).a, l, n); if (!p) return ri(0); size_t mx = o.t->k == Type::Str ? ~0ull : o.t->w / 8; string r; int c; while (r.size() < mx && (c = fgetc(p)) >= 0) { r += (char)c; if (c == '\n') break; } if (r.empty()) return ri(0); size_t z = r.size(); storeAs(o.l, o.t, f, Value::mkStr(std::move(r))); return ri((i64)z); }); }
  if (n == "$ferror") { Ex* a = L(0); OutA o; if (k.size() > 1) o = outA(this, k[1]); return I([=](Frame* f) { u32 d = (u32)a->ev(f).a; if (!ioErr && !(d >> 31 && fdFile(d))) { badFd(d, l, n); ioErr = EBADF; } int e = ioErr; if (o.l) storeAs(o.l, o.t, f, Value::mkStr(e ? strerror(e) : "")); return ri(e); }); }
  if (n == "$fscanf" || n == "$sscanf") { Ex *a = L(0), *fm = L(1); vector<OutA> o; for (size_t i = 2; i < k.size(); i++) o.push_back(outA(this, k[i])); bool file = n[1] == 'f'; auto raw = [&](BX* b) -> Ex* { return b->op == BO::Conv && b->k[0]->ty->bits() && b->k[0]->ty->four ? lower(b->k[0]) : nullptr; }; Ex *rs = file ? nullptr : raw(k[0]), *rf = raw(k[1]);
    return I([=](Frame* f) { Value x, y; for (Ex* r : {rs, rf}) if (r) { Value q; r->evv(f, q); if (q.hasX()) return ri(-1); }   // x나 z가 든 형식이나 문자열은 EOF (21.3.4.3)
      string fs = fm->evp(f, y)->str(); ScanSrc sr; string str; if (!file) { str = a->evp(f, x)->str(); sr.s = &str; return ri(scanRun(sr, fs, o, f, s, l, n)); } IoScope io; sr.f = useFd((u32)a->ev(f).a, l, n); return ri(sr.f ? scanRun(sr, fs, o, f, s, l, n) : -1); }); }
  if (n == "$fread") {
    BX* d = k[0]; Lx* lx = lowerL(d); Type* dt = d->ty; Ex* fd = L(1); Ex *a = k.size() > 2 && k[2]->op != BO::Null ? lower(conv(k[2], tyInteger, l)) : nullptr, *c = k.size() > 3 ? lower(conv(k[3], tyInteger, l)) : nullptr;
    return I([=](Frame* f) { IoScope io; FILE* p = useFd((u32)fd->ev(f).a, l, n); if (!p) return ri(0); i64 got = 0; auto one = [&](Loc q, const Type* t) { u32 nb = (t->w + 7) / 8; u32 nw = nW(nb * 8); vector<u64> w(nw * 2); u32 i = 0; for (; i < nb; i++) { int ch = fgetc(p); if (ch < 0) break; u32 bit = (nb - 1 - i) * 8; w[bit / 64] |= (u64)(u8)ch << (bit % 64); got++; } if (i) for (u32 j = i; j < nb; j++) { u32 bit = (nb - 1 - j) * 8; for (u32 h : {0u, nw}) w[h + bit / 64] |= 255ull << (bit % 64); } if (!i) return false; u64* z = WTMP(t->w); wv::resize(z, t->w, w.data(), nb * 8, false); storeInt(q, z, t->w); return i == nb; }; Loc L; lx->loc(f, L); if (!L.v) return ri(0); if (dt->bits()) { one(L, dt); return ri(got); } if (!dt->array() || !dt->el->bits() || dt->k == Type::Assoc) return ri(0); i64 lo = dt->k == Type::Fixed ? std::min(dt->l, dt->r) : 0, hi = dt->k == Type::Fixed ? std::max(dt->l, dt->r) : (i64)L.v->g->size() - 1; i64 st = a ? i32v(a, f) : lo, cnt = c ? i32v(c, f) : hi - st + 1; string rg = dt->k == Type::Fixed ? strf("[%lld:%lld]", (long long)dt->l, (long long)dt->r) : strf("[0:%lld]", (long long)hi); if (a && (st < lo || st > hi)) { rtWarn(l, "%s's start argument (%lld) is outside memory range %s.", n.c_str(), (long long)st, rg.c_str()); return ri(0); } if (a && cnt > hi - st + 1) { rtWarn(l, "%s's count argument (%lld) is too large for start (%lld) and memory range %s.", n.c_str(), (long long)cnt, (long long)st, rg.c_str()); cnt = hi - st + 1; }
      for (i64 i = 0; i < cnt && st + i <= hi; i++) { if (st + i < lo) break; Loc q = L; i64 pos = dt->k == Type::Fixed ? dt->pos(st + i) : st + i; q.leaf += dt->k == Type::Fixed ? (u32)pos : 0; q.v = &L.v->g->at((size_t)pos); q.w = dt->el->w; q.dyn = dt->k != Type::Fixed; if (!one(q, dt->el)) break; } return ri(got); }); }
  if (n == "$countdrivers") {
    Lx* lx = lowerL(k[0]); vector<OutA> o; for (size_t i = 1; i < k.size(); i++) o.push_back(outA(this, k[i]));
    return I([=](Frame* f) { Loc q; lx->loc(f, q); u32 c[3] = {0, 0, 0}, bit = q.part ? (u32)q.lsb : 0; V2 u{0, 0}; bool fo = isForced(q.sig, q.leaf, bit, u); countDrivers(q.sig, q.leaf, bit, c); u32 n = c[0] + c[1] + c[2], r[5] = {fo, n, c[0], c[1], c[2]}; for (size_t i = 0; i < o.size(); i++) storeAs(o[i].l, o[i].t, f, Value::mkInt(32, r[i])); return ri(n > 1); }); }
  if (n == "$test$plusargs") { Ex* a = L(0); return I([=](Frame* f) { Value x; string p = a->evp(f, x)->str(); for (auto& q : opt.plusargs) if (q.compare(0, p.size(), p) == 0) return ri(1); return ri(0); }); }
  if (n == "$value$plusargs") { Ex* a = L(0); OutA o = outA(this, k[1]); return I([=](Frame* f) { Value x; string p = a->evp(f, x)->str(); size_t c = p.find('%'); if (c == string::npos) return ri(0); string pre = p.substr(0, c), fs = p.substr(c); size_t z = 1; while (z < fs.size() && isdigit((u8)fs[z])) z++; char t = z < fs.size() ? (char)tolower(fs[z]) : 0; for (auto& q : opt.plusargs) { if (q.compare(0, pre.size(), pre)) continue; string v = q.substr(pre.size()); if (t == 's') { storeAs(o.l, o.t, f, Value::mkStr(v)); return ri(1); } if (v.empty()) { storeAs(o.l, o.t, f, Value::mkInt(32, 0)); return ri(1); }
    if (strchr("bohxd", t)) { Value r; if (!plusInt(v, t == 'x' ? 'h' : t, std::max(64u, o.t->bits() ? o.t->w : 64), r)) outStr(1, strf("WARNING: %s: $value$plusargs: invalid value '%s'\n", locStr(l).c_str(), v.c_str())); storeAs(o.l, o.t, f, r, true); return ri(1); }
    const char* cs = v.c_str(); char* end; double d = strtod(cs, &end); storeAs(o.l, o.t, f, Value::mkReal(end == cs ? 0 : d)); if (*end) { outStr(1, strf("WARNING: %s: $value$plusargs: invalid value '%s'\n", locStr(l).c_str(), v.c_str())); } return ri(1); } return ri(0); }); }
  if (n == "$system") { Ex* a = k.empty() ? nullptr : L(0); return I([=](Frame* f) { flushAll(); Value x; return ri(a ? system(a->evp(f, x)->str().c_str()) : system(nullptr)); }); } if (n == "$getenv") { Ex* a = L(0); return V([=](Frame* f, Value& o) { Value x; const char* v = getenv(a->evp(f, x)->str().c_str()); o = Value::mkStr(v ? v : ""); }); }
  if (n == "$q_full") { Ex* a = lower(conv(k[0], tyInteger, l)); OutA o = outA(this, k[1]); return I([=](Frame* f) { auto it = qms.find(i32v(a, f)); if (it == qms.end()) { storeAs(o.l, o.t, f, Value::mkInt(32, 2)); return ri(0); } storeAs(o.l, o.t, f, Value::mkInt(32, 0)); return ri(it->second.q.size() >= it->second.max); }); }
  if (n == "$sampled") return lowerSampled(k[0]);
  if (n == "$get_initial_random_seed") return I([=](Frame*) { return ri((i64)opt.seed); });
  if (Ex* e = lowerSys2(b)) return e;
  err(l, "system function '%s' is not supported", n.c_str()); throw CompileError{};
}
