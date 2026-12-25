// 명령행 처리와 전체 흐름
#include <fstream>
#include <sstream>
#include "ast.h"
#include "sim.h"

static const char* kUsage =
  "사용법: vsim [옵션] 파일... [+plusarg...]\n"
  "  -s <모듈>          최상위 모듈 지정\n"
  "  -I <dir>, +incdir+<dir>    include 경로\n"
  "  -D <이름[=값]>, +define+   매크로 정의\n"
  "  -y <dir>, -v <파일>        라이브러리 경로/파일 (+libext+.v)\n"
  "  -P <모듈.파라미터=값>      최상위 파라미터 변경\n"
  "  -f <파일>          명령행 인자를 파일에서 읽기\n"
  "  -g1995|2001|2005|2009|2012|2017|2023   언어 세대 (기본 2017)\n"
  "  -gspecify          specify 블록의 경로 지연/타이밍 체크 사용\n"
  "  -ginterconnect     모듈 포트에 버퍼를 두어 SDF의 INTERCONNECT, PORT 지연을 적용 (-gspecify와 함께)\n"
  "  -Tmin|-Ttyp|-Tmax  min:typ:max 선택\n"
  "  -u                 파일마다 따로 컴파일 단위($unit)를 둔다\n"
  "  -dumpfile=<파일>   $dumpfile이 없을 때의 덤프 파일 이름\n"
  "  -sdf-warn | -sdf-info | -sdf-verbose   $sdf_annotate의 메시지 출력\n"
  "  --timescale <단위/정밀도>  `timescale이 없는 모듈의 기본값\n"
  "  --seed <n>         난수 시드\n"
  "  -E | --parse-only | --compile-only   단계별 중단\n"
  "  --stats            실행 통계 출력\n";

static void split(const string& s, char d, const std::function<void(const string&)>& f) { std::stringstream ss(s); string x; while (std::getline(ss, x, d)) if (!x.empty()) f(x); }
static void addDef(const string& s) { size_t e = s.find('='); opt.defines.push_back(e == string::npos ? std::pair<string, string>{s, "1"} : std::pair<string, string>{s.substr(0, e), s.substr(e + 1)}); }

static void parseArgs(const vector<string>& a) {
  for (size_t i = 0; i < a.size(); i++) {
    const string& s = a[i];
    auto val = [&](size_t n) -> string { if (s.size() > n) return s.substr(n); if (i + 1 >= a.size()) { fprintf(stderr, "option %s needs a value\n", s.c_str()); exit(2); } return a[++i]; };
    if (s.empty()) continue;
    if (s[0] == '+') {
      if (s.rfind("+incdir+", 0) == 0) split(s.substr(8), '+', [](const string& x) { opt.incdirs.push_back(x); });
      else if (s.rfind("+define+", 0) == 0) split(s.substr(8), '+', addDef);
      else if (s.rfind("+libext+", 0) == 0) split(s.substr(8), '+', [](const string& x) { opt.libexts.push_back(x); });
      else if (s.rfind("+timescale+", 0) == 0) { opt.timescale = s.substr(11); if (!opt.timescale.empty() && opt.timescale.back() == '+') opt.timescale.pop_back(); }
      else opt.plusargs.push_back(s.substr(1));
      continue;
    }
    if (s[0] != '-' || s == "-") { opt.files.push_back(s); continue; }
    if (s == "-h" || s == "--help") { fputs(kUsage, stdout); exit(0); }
    if (s == "--version" || s == "-V") { puts("SamVerilogSim 0.1"); exit(0); }
    if (s == "-E") opt.preprocOnly = true;
    else if (s == "--parse-only") opt.parseOnly = true;
    else if (s == "--compile-only" || s == "-tnull") opt.compileOnly = true;
    else if (s == "--stats") opt.stats = true;
    else if (s == "--seed") { opt.seed = strtoul(val(99).c_str(), nullptr, 0); opt.seedGiven = true; }
    else if (s == "--timescale") opt.timescale = val(99);
    else if (s == "-u") opt.sepUnits = true;
    else if (s == "-sdf-warn") opt.sdfWarn = true; else if (s == "-sdf-info") opt.sdfInfo = true; else if (s == "-sdf-verbose") opt.sdfWarn = opt.sdfInfo = true;
    else if (s == "-vcd") {} else if (s.rfind("-dumpfile=", 0) == 0) opt.dumpfile = s.substr(10);
    else if (s == "-lxt" || s == "-lxt2" || s == "-fst" || s.rfind("-lxt-", 0) == 0 || s.rfind("-lxt2-", 0) == 0 || s.rfind("-fst-", 0) == 0) fprintf(stderr, "warning: %s: only VCD dump files are supported\n", s.c_str());
    else if (s == "-s" || s == "--top") opt.tops.push_back(val(99));
    else if (s == "-o" || s == "-t" || s == "-l" || s == "-L" || s == "-m") val(99);
    else if (s == "-Tmin") opt.mtm = 0; else if (s == "-Ttyp") opt.mtm = 1; else if (s == "-Tmax") opt.mtm = 2;
    else if (s == "-gspecify") opt.specify = true; else if (s == "-gno-specify") opt.specify = false;
    else if (s == "-gno-strict-declaration") opt.strictNV = opt.strictParam = false; else if (s == "-gstrict-declaration") opt.strictNV = opt.strictParam = true;
    else if (s == "-gno-strict-net-var-declaration") opt.strictNV = false; else if (s == "-gstrict-net-var-declaration") opt.strictNV = true;
    else if (s == "-gno-strict-parameter-declaration") opt.strictParam = false; else if (s == "-gstrict-parameter-declaration") opt.strictParam = true;
    else if (s == "-gno-assertions") opt.assertions = false; else if (s == "-gassertions") opt.assertions = opt.unsupAssert = true; else if (s == "-gsupported-assertions") opt.unsupAssert = false;
    else if (s == "-gxtypes") opt.xtypes = true; else if (s == "-gno-xtypes") opt.xtypes = false;
    else if (s == "-gno-io-range-error") opt.ioRange = false; else if (s == "-gio-range-error") opt.ioRange = true;
    else if (s == "-w") diag.noWarn = true;
    else if (s.rfind("-g", 0) == 0) {
      string g = s.substr(2);
      if (g == "1995" || g == "1") opt.gen = 1995; else if (g == "2001" || g == "2001-noconfig" || g == "2") opt.gen = 2001; else if (g == "2005") opt.gen = 2005; else if (g == "2005-sv") opt.gen = 2006;
      else if (g == "2009") opt.gen = 2009; else if (g == "2012") opt.gen = 2012; else if (g == "2017" || g == "2x") opt.gen = 2017; else if (g == "2023") opt.gen = 2023;
      else if (g == "interconnect") opt.interconnect = true; else if (g == "no-interconnect") opt.interconnect = false;
      else if (g != "xtypes" && g != "strict-ca-eval" && g != "strict-expr-width" && g != "shared-loop-index" && g != "no-icarus-misc" && g != "no-verilog-ams") fprintf(stderr, "warning: option %s is not supported and is ignored\n", s.c_str());
    }
    else if (s.rfind("-I", 0) == 0) opt.incdirs.push_back(val(2));
    else if (s.rfind("-D", 0) == 0) addDef(val(2));
    else if (s.rfind("-y", 0) == 0) opt.libdirs.push_back(val(2));
    else if (s.rfind("-Y", 0) == 0) opt.libexts.push_back(val(2));
    else if (s == "-v") opt.libfiles.push_back(val(99));
    else if (s.rfind("-P", 0) == 0) { string v = val(2); size_t e = v.find('='); if (e != string::npos) opt.params.push_back({v.substr(0, e), v.substr(e + 1)}); }
    else if (s.rfind("-s", 0) == 0 && s.size() > 2) opt.tops.push_back(s.substr(2));
    else if (s.rfind("-f", 0) == 0 || s.rfind("-c", 0) == 0) {
      string fn = val(2); std::ifstream f(fn); if (!f) { fprintf(stderr, "cannot open command file %s\n", fn.c_str()); exit(2); }
      vector<string> v; string line; while (std::getline(f, line)) { size_t c = line.find("//"); if (c != string::npos && (c == 0 || isspace((u8)line[c - 1]))) line.resize(c); if (!line.empty() && line[0] == '#') continue; std::stringstream ss(line); string w; while (ss >> w) v.push_back(w); }
      parseArgs(v);
    }
    else if (s[1] == 'W' || s[1] == 'p' || s[1] == 'B' || s[1] == 'S' || s == "-n" || s == "-N") {}
    else { fprintf(stderr, "unknown option %s\n%s", s.c_str(), kUsage); exit(2); }
  }
}

int main(int argc, char** argv) {
  parseArgs(vector<string>(argv + 1, argv + argc));
  if (opt.files.empty()) { fputs(kUsage, stderr); return 2; }
  try {
    if (opt.sepUnits && !opt.preprocOnly) {   // 파일마다 매크로와 $unit을 새로 시작한다
      ParseResult res{}; bool std = false;
      for (auto& f : opt.files) { PreOut po = preprocess({f}, true); if (diag.errors) return 2; res.unit = nullptr; if (!std && opt.gen >= 2009 && usesStd(po.text)) { std = true; parseStd(res); } parseTokens(lex(po), res, false); if (diag.errors) return 2; }
      if (opt.parseOnly) return 0;
      return simulate(res);
    }
    PreOut po = preprocess(opt.files);
    if (opt.preprocOnly) { fwrite(po.text.data(), 1, po.text.size(), stdout); return diag.errors ? 2 : 0; }
    if (diag.errors) return 2;
    ParseResult res{}; if (opt.gen >= 2009 && usesStd(po.text)) parseStd(res);
    parseTokens(lex(po), res, false);
    if (diag.errors) return 2;
    if (opt.parseOnly) return 0;
    return simulate(res);
  } catch (CompileError&) { fflush(stdout); return 2; }
}
