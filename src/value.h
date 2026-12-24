// 런타임 값: 4-state 벡터, 실수, 문자열, 핸들, 집합체
// 비트 인코딩 (a,b): 0=(0,0) 1=(1,0) z=(0,1) x=(1,1)
#pragma once
#include <alloca.h>
#include <map>
#include "common.h"

struct V2 { u64 a, b; };
inline u64 maskW(u32 w) { return w >= 64 ? ~0ull : (1ull << w) - 1; }
inline u32 nW(u32 w) { return (w + 63) / 64; }
inline i64 sext(u64 v, u32 w) { return w >= 64 ? (i64)v : (i64)(v << (64 - w)) >> (64 - w); }
inline u64 topMask(u32 w) { return w % 64 ? (1ull << (w % 64)) - 1 : ~0ull; }
#define WTMP(w) ((u64*)alloca(nW(w) * 16))

// ---- 여러 워드 벡터 연산. 배치: a[0..n), b[0..n). 최상위 여분 비트는 항상 0 ----
namespace wv {
inline void zero(u64* d, u32 w) { memset(d, 0, nW(w) * 16); }
void allX(u64* d, u32 w); void allZ(u64* d, u32 w);
inline bool hasX(const u64* s, u32 w) { u32 n = nW(w); for (u32 i = 0; i < n; i++) if (s[n + i]) return true; return false; }
inline void copy(u64* d, const u64* s, u32 w) { memcpy(d, s, nW(w) * 16); }
inline bool same(const u64* x, const u64* y, u32 w) { return !memcmp(x, y, nW(w) * 16); }
void resize(u64* d, u32 dw, const u64* s, u32 sw, bool sg);     // d와 s는 겹치지 않아야 한다
void extract(u64* d, u32 dw, const u64* s, u32 sw, i64 lsb);    // 범위 밖은 x
void extract0(u64* d, u32 dw, const u64* s, u32 sw, i64 lsb);   // 범위 밖은 0
void insert(u64* d, u32 dw, const u64* s, u32 sw, i64 lsb);     // d의 [lsb+:sw]에 s를 넣는다. 범위 밖은 버린다
inline V2 bit(const u64* s, u32 w, u32 i) { u32 n = nW(w); return {s[i / 64] >> (i % 64) & 1, s[n + i / 64] >> (i % 64) & 1}; }
inline void setBit(u64* s, u32 w, u32 i, u32 a, u32 b) { u32 n = nW(w); u64 m = 1ull << (i % 64); if (a) s[i / 64] |= m; else s[i / 64] &= ~m; if (b) s[n + i / 64] |= m; else s[n + i / 64] &= ~m; }
void add(u64* d, const u64* x, const u64* y, u32 w); void sub(u64* d, const u64* x, const u64* y, u32 w); void neg(u64* d, const u64* x, u32 w);
void mul(u64* d, const u64* x, const u64* y, u32 w); void divmod(u64* q, u64* r, const u64* x, const u64* y, u32 w, bool sg);   // q, r 중 하나는 null 가능
void pow(u64* d, const u64* x, u32 w, bool xs, const u64* y, u32 yw, bool ys);
void shl(u64* d, const u64* x, u32 w, u64 n); void shr(u64* d, const u64* x, u32 w, u64 n, bool arith);
int cmp(const u64* x, const u64* y, u32 w, bool sg);   // x/z 없음 가정
int redOr(const u64* s, u32 w);   // 0,1,2(x)
int redAnd(const u64* s, u32 w); int redXor(const u64* s, u32 w);
string dec(const u64* s, u32 w, bool sg); void fromDec(u64* d, u32 w, const char* s, size_t n);
double toReal(const u64* s, u32 w, bool sg); void fromReal(u64* d, u32 w, double r);
}  // namespace wv

struct WaitList;
struct Obj { u32 ref = 0; u8 otype = 0; WaitList* waiters = nullptr; virtual ~Obj(); };
struct StrRep { u32 ref; string s; };
struct Agg;

enum class VK : u8 { None, Int, Real, Str, Obj, Agg, Ptr };
struct Value {
  VK k = VK::None; u8 aux = 0; u32 w = 0;
  union { struct { u64 a, b; }; u64* p; double r; StrRep* s; ::Obj* o; Agg* g; void* ptr; };
  Value() : a(0), b(0) {}
  Value(const Value& v) : a(0), b(0) { assign(v); }
  Value(Value&& v) noexcept : k(v.k), aux(v.aux), w(v.w), a(v.a), b(v.b) { v.k = VK::None; }
  ~Value() { if (k > VK::Real || (k == VK::Int && w > 64)) drop(); }
  Value& operator=(const Value& v) { if (this != &v) { Value t(v); swap(t); } return *this; }
  Value& operator=(Value&& v) noexcept { swap(v); return *this; }
  void swap(Value& v) noexcept { char t[sizeof(Value)]; memcpy(t, (void*)this, sizeof t); memcpy((void*)this, (void*)&v, sizeof t); memcpy((void*)&v, t, sizeof t); }
  void assign(const Value& v); void drop(); void clear() { if (k > VK::Real || (k == VK::Int && w > 64)) drop(); k = VK::None; w = 0; a = b = 0; }

  static Value mkInt(u32 w, u64 a, u64 b = 0) { Value v; v.k = VK::Int; v.w = w; if (w <= 64) { v.a = a & maskW(w); v.b = b & maskW(w); } else { v.p = (u64*)calloc(nW(w), 16); v.p[0] = a; v.p[nW(w)] = b; } return v; }
  static Value mkWide(u32 w, const u64* s) { Value v; v.k = VK::Int; v.w = w; if (w <= 64) { v.a = s[0]; v.b = s[1]; } else { v.p = (u64*)malloc(nW(w) * 16); memcpy(v.p, s, nW(w) * 16); } return v; }
  static Value mkX(u32 w); static Value mkZ(u32 w);
  static Value mkReal(double d) { Value v; v.k = VK::Real; v.r = d; return v; }
  static Value mkStr(string s) { if (memchr(s.data(), 0, s.size())) std::erase(s, '\0'); Value v; v.k = VK::Str;   // string에는 0 문자가 들어가지 않는다 (6.16)
    v.s = s.empty() ? nullptr : new StrRep{1, std::move(s)}; return v; }
  static Value mkObj(::Obj* o) { Value v; v.k = VK::Obj; v.o = o; if (o) o->ref++; return v; }
  static Value mkAgg(Agg* g) { Value v; v.k = VK::Agg; v.g = g; return v; }

  const u64* words() const { return w <= 64 ? &a : p; }
  u64* words() { return w <= 64 ? &a : p; }
  V2 v2() const { return w <= 64 ? V2{a, b} : V2{p[0], p[nW(w)]}; }
  bool hasX() const { return w <= 64 ? b != 0 : wv::hasX(p, w); }
  const string& str() const { static const string e; return s ? s->s : e; }
  i64 toI64(bool sg) const { return w <= 64 ? (sg ? sext(a, w) : (i64)a) : (i64)p[0]; }
  bool isTrue() const { return k == VK::Real ? r != 0 : k == VK::Int ? wv::redOr(words(), w) == 1 : k == VK::Obj ? o != nullptr : false; }
};
static_assert(sizeof(Value) == 24);

struct AKey {   // 연관 배열 키
  bool isStr = false; u64 v = 0; string s;
  bool operator<(const AKey& o) const { return isStr ? s < o.s : v < o.v; }
};
struct Agg {
  enum K : u8 { Fixed, Struct, Dyn, Queue, Assoc } k; WaitList* waiters = nullptr;
  vector<Value> v; size_t head = 0;             // Queue: v[head..]
  std::map<AKey, Value>* m = nullptr; Value* dflt = nullptr;
  const struct Type* ut = nullptr;              // unpacked union의 타입. v의 마지막 칸이 지금 멤버의 번호다
  explicit Agg(K kk) : k(kk) {}
  Agg(const Agg& o); ~Agg();
  size_t size() const { return k == Assoc ? m->size() : v.size() - head; }
  Value& at(size_t i) { return v[head + i]; }
  void popFront() { v[head].clear(); head++; if (head > 32 && head * 2 > v.size()) { v.erase(v.begin(), v.begin() + head); head = 0; } }
  void pushFront(Value x) { if (head) v[--head] = std::move(x); else { size_t grow = v.size() / 2 + 4; v.insert(v.begin(), grow, Value()); head = grow; v[--head] = std::move(x); } }
  void norm() { if (head) { v.erase(v.begin(), v.begin() + head); head = 0; } }
};

// 숫자 리터럴 해석
bool parseBased(const string& text, char base, u32 w, bool extendXZ, u64* out);
string valToBin(const Value& v);
