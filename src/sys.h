// 출력, 파일, 형식 문자열
#pragma once
#include "rt.h"
#include "elab.h"
#include "nodes.h"

struct FmtArg { BX* b; Ex* e; Type* t; };
string formatArgs(const vector<FmtArg>& a, size_t i0, char def, Frame* f, Scope* sc, SrcLoc l, const char* name, bool firstIsFmt);
string fmtBits(const Value& v, bool sg, char conv, int width, bool zero, bool left);
string fmtP(const Value& v, const Type* t, bool nested = false);
string fmtTime(const Value& v, bool sg, int width, bool zero, Scope* sc, int prec = -1);
void outStr(u32 fd, const string& s); FILE* fdFile(u32 fd); u32 fdOpen(const string& name, const string* mode); void fdClose(u32 fd); void flushAll();
FmtArg mkArg(Elab* E, BX* b);
struct FnEx : ValEx { std::function<void(Frame*, Value&)> fn; void evv(Frame* f, Value& o) override { fn(f, o); } V2 ev(Frame* f) override { Value t; fn(f, t); return t.v2(); } };
u64* curRng(); u64 seedRng(u32 seed); string rngText(u64 r); bool rngFrom(const string& s, u64& r); Ex* mkBox(Ex* e, const Type* t);
u32 rngNext(u64* r); u64 rngFork();   // rngNext: 상태 r의 다음 난수. rngFork: 지금 스레드의 다음 난수로 만든 새 상태(새 객체용)
struct FnTask : SysTask { std::function<int(Frame*, Thread*)> fn; int run(Frame* f, Thread* t) override { return fn(f, t); } };
extern int tfUnit, tfPrec, tfWidth; extern string tfSuffix; void tfReset();
void vcdFile(const string& n); struct VcdItem { Scope* sc = nullptr; Symbol* sym = nullptr; Signal* sig = nullptr; Value* v = nullptr; const Type* t = nullptr; string name; };   // 스코프, 변수, 배열 원소 중 하나
void vcdVars(const vector<VcdItem>& a, int levels); void vcdCtl(int op); void vcdClose();
int distRandom(int* seed, const string& kind, int a, int b); int lrmRandom(int* seed);
extern int gRandSeed;
