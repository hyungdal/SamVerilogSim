// 공통 기반: 문자열 인터닝, 소스 위치, 진단 메시지
#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t;
using i32 = int32_t; using i64 = int64_t;
using std::string; using std::vector;

// 인터닝된 식별자. 포인터 비교로 같은지 판단한다.
using Atom = const string*;
Atom intern(std::string_view s);

struct SrcLoc { u32 file = 0, line = 0, seq = 0; };   // seq: 전처리 뒤 토큰의 순번. 선언이 사용보다 먼저인지 비교한다
const string& fileName(u32 id);
u32 fileId(const string& name);
string locStr(SrcLoc l);

struct CompileError { };      // 복구 불가능한 컴파일 오류
struct Diag {
  int errors = 0, warnings = 0;
  bool noWarn = false, mute = false;   // mute: 메시지를 내지 않는다(실행 중에 SDF의 조건식을 읽을 때)
  int maxErrors = 30;
};
extern Diag diag;
void errorAt(SrcLoc l, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void warnAt(SrcLoc l, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
[[noreturn]] void fatalAt(SrcLoc l, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
string strf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

struct Options {
  vector<string> files, incdirs, libdirs, libexts{".v", ".sv"}, libfiles, tops, plusargs;
  vector<std::pair<string, string>> defines, params;
  int gen = 2017;            // 언어 세대 (1995, 2001, 2005, 2009, 2012, 2017, 2023)
  bool preprocOnly = false, parseOnly = false, compileOnly = false;
  bool specify = false;      // specify 블록 지연 사용
  bool interconnect = false; // -ginterconnect: 모듈 포트를 바깥 net과 합치지 않아 INTERCONNECT 지연을 줄 수 있다
  bool strictNV = true, strictParam = true;   // 선언 전에 쓴 net·변수, parameter를 오류로 볼지
  bool xtypes = true;        // wire real, wire bit 같은 Icarus 확장을 받을지
  bool ioRange = true;       // 스칼라 포트에 벡터 선언을 오류로 볼지(-gno-io-range-error면 경고)
  int mtm = 1;               // min:typ:max 선택 (0,1,2)
  bool stats = false;
  bool assertions = true, unsupAssert = true;   // -gno-assertions, -gsupported-assertions
  bool sepUnits = false;     // -u: 파일마다 따로 $unit을 둔다 (3.12.1)
  bool sdfWarn = false, sdfInfo = false;
  string dumpfile = "dump.vcd";
  u32 seed = 0; bool seedGiven = false;
  string timescale;
};
extern Options opt;
