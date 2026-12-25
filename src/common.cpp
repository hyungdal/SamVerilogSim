#include "common.h"

Diag diag;
Options opt;

Atom intern(std::string_view s) {
  static std::unordered_map<std::string_view, std::unique_ptr<string>> tab;
  auto it = tab.find(s);
  if (it != tab.end()) return it->second.get();
  auto p = std::make_unique<string>(s);
  Atom a = p.get();
  tab.emplace(std::string_view(*a), std::move(p));
  return a;
}

static vector<string> gFiles{"<none>"};
const string& fileName(u32 id) { return gFiles[id < gFiles.size() ? id : 0]; }
u32 fileId(const string& name) {
  static std::unordered_map<string, u32> ids;
  auto [it, isNew] = ids.emplace(name, (u32)gFiles.size());
  if (isNew) gFiles.push_back(name);
  return it->second;
}
string locStr(SrcLoc l) { return l.line ? fileName(l.file) + ":" + std::to_string(l.line) : string("<cmdline>"); }

static void vmsg(SrcLoc l, const char* kind, const char* fmt, va_list ap) {
  if (diag.mute) return;
  char buf[2048];
  vsnprintf(buf, sizeof buf, fmt, ap);
  fflush(stdout);
  fprintf(stderr, "%s: %s: %s\n", locStr(l).c_str(), kind, buf);
}
void errorAt(SrcLoc l, const char* fmt, ...) {
  va_list ap; va_start(ap, fmt); vmsg(l, "error", fmt, ap); va_end(ap);
  if (++diag.errors >= diag.maxErrors) { if (!diag.mute) fprintf(stderr, "too many errors\n"); throw CompileError{}; }
}
void warnAt(SrcLoc l, const char* fmt, ...) {
  diag.warnings++;
  if (diag.noWarn) return;
  va_list ap; va_start(ap, fmt); vmsg(l, "warning", fmt, ap); va_end(ap);
}
void fatalAt(SrcLoc l, const char* fmt, ...) {
  va_list ap; va_start(ap, fmt); vmsg(l, "error", fmt, ap); va_end(ap);
  diag.errors++;
  throw CompileError{};
}
string strf(const char* fmt, ...) {
  va_list ap; va_start(ap, fmt);
  char buf[1024];
  int n = vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  if (n < (int)sizeof buf) return string(buf, n);
  string s(n + 1, 0);
  va_start(ap, fmt); vsnprintf(s.data(), n + 1, fmt, ap); va_end(ap);
  s.resize(n);
  return s;
}
