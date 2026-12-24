// 전처리기: `define/`include/`ifdef 계열을 처리하고, 나머지 지시어는 lexer로 넘긴다.
#include <fstream>
#include <sstream>
#include <ctime>
#include <deque>
#include "token.h"

namespace {
struct Macro { bool hasArgs = false; vector<string> args; vector<std::pair<bool, string>> defs; string body; SrcLoc loc; };
struct In { string s; size_t p = 0; u32 file = 0, line = 1; const Macro* mac = nullptr; string macName; };
struct Cond { bool active, taken, parentActive, sawElse; SrcLoc loc; };

bool isId0(char c) { return isalpha((u8)c) || c == '_'; }
bool isId(char c) { return isalnum((u8)c) || c == '_' || c == '$'; }

struct Preproc {
  std::unordered_map<string, Macro> macros;
  std::deque<In> st;   // push_back 후에도 참조가 유효해야 한다
  vector<Cond> conds;
  PreOut out;
  int strMode = 0;    // `" ... `" 안쪽

  SrcLoc loc() { for (auto it = st.rbegin(); it != st.rend(); ++it) if (!it->mac) return {it->file, it->line}; return {}; }
  bool active() { return conds.empty() || conds.back().active; }
  void seg() {
    SrcLoc l = loc();
    out.segs.push_back({out.text.size(), l.file, l.line, !st.empty() && st.back().mac});
  }
  void put(char c) { out.text += c; }

  static bool readFile(const string& fn, string& s) {
    std::ifstream f(fn, std::ios::binary);
    if (!f.is_open()) return false;
    std::stringstream ss; ss << f.rdbuf(); s = ss.str();
    if (s.size() >= 3 && !memcmp(s.data(), "\xEF\xBB\xBF", 3)) s.erase(0, 3);
    if (s.find('\r') != string::npos) { string t; for (size_t i = 0; i < s.size(); i++) if (!(s[i] == '\r' && i + 1 < s.size() && s[i + 1] == '\n')) t += s[i]; s.swap(t); }
    return true;
  }

  void defineSimple(const string& n, const string& v) { Macro m; m.body = v; macros[n] = m; }

  void popIn() {
    bool isFile = !st.back().mac; st.pop_back();
    if (!st.empty()) seg();
    if (isFile) put('\n');
  }
  bool top() { while (!st.empty() && st.back().p >= st.back().s.size()) { popIn(); } return !st.empty(); }

  // 현재 입력에서 같은 줄의 나머지(지시어 인자)를 읽는다.
  string restOfLine(In& in) {
    string r;
    while (in.p < in.s.size() && in.s[in.p] != '\n') {
      if (in.s[in.p] == '/' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '/') { while (in.p < in.s.size() && in.s[in.p] != '\n') in.p++; break; }
      if (in.s[in.p] == '/' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '*') { skipBlock(in); r += ' '; continue; }
      r += in.s[in.p++];
    }
    return r;
  }
  void skipBlock(In& in) {
    SrcLoc l = loc(); in.p += 2;
    while (in.p < in.s.size() && !(in.s[in.p] == '*' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '/')) { if (in.s[in.p] == '\n') { in.line++; put('\n'); } in.p++; }
    if (in.p >= in.s.size()) { errorAt(l, "unterminated comment"); return; }
    in.p += 2;
  }
  void skipSp(In& in, bool nl = false) {
    while (in.p < in.s.size()) {
      char c = in.s[in.p];
      if (c == ' ' || c == '\t' || c == '\r' || c == '\f') in.p++;
      else if (nl && c == '\n') { in.p++; in.line++; put('\n'); }
      else if (c == '\\' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '\n') { in.p += 2; in.line++; put('\n'); }
      else break;
    }
  }
  string ident(In& in) {
    string r;
    if (in.p < in.s.size() && in.s[in.p] == '\\') { in.p++; while (in.p < in.s.size() && !isspace((u8)in.s[in.p])) r += in.s[in.p++]; return r; }
    if (in.p < in.s.size() && isId0(in.s[in.p])) while (in.p < in.s.size() && isId(in.s[in.p])) r += in.s[in.p++];
    return r;
  }
  string pasted(In& in) { string r = ident(in); while (in.mac && in.p < in.s.size() && in.s[in.p] == '\x03') { in.p++; while (in.p < in.s.size() && isId(in.s[in.p])) r += in.s[in.p++]; } return r; }   // 매크로 안에서 ``로 이어 붙인 이름

  void doDefine(In& in) {
    SrcLoc l = loc();
    skipSp(in);
    bool esc = in.p < in.s.size() && in.s[in.p] == '\\';
    string name = pasted(in);
    if (name.empty()) { errorAt(l, "`define: macro name expected"); restOfLine(in); return; }
    if (esc && in.p + 1 < in.s.size() && in.s[in.p + 1] == '(') in.p++;   // 이스케이프된 이름은 공백으로 끝난다
    static const std::unordered_set<string> reserved = {"define", "undef", "undefineall", "ifdef", "ifndef", "else", "elsif", "endif", "include", "timescale", "resetall",
      "default_nettype", "line", "pragma", "celldefine", "endcelldefine", "begin_keywords", "end_keywords", "unconnected_drive", "nounconnected_drive", "__FILE__", "__LINE__"};
    if (reserved.count(name)) { errorAt(l, "`define: cannot redefine compiler directive `%s", name.c_str()); }
    Macro m; m.loc = l;
    if (in.p < in.s.size() && in.s[in.p] == '(') {
      m.hasArgs = true; in.p++;
      for (;;) {
        ws(in);
        if (in.p < in.s.size() && in.s[in.p] == ')' && m.args.empty()) { in.p++; break; }
        string a = ident(in);
        if (a.empty()) { errorAt(l, "`define %s: bad formal argument list", name.c_str()); restOfLine(in); return; }
        ws(in);
        std::pair<bool, string> d{false, ""};
        if (in.p < in.s.size() && in.s[in.p] == '=') { in.p++; d.first = true; d.second = trim(argText(in)); }
        m.args.push_back(a); m.defs.push_back(d);
        if (in.p < in.s.size() && in.s[in.p] == ',') { in.p++; continue; }
        if (in.p < in.s.size() && in.s[in.p] == ')') { in.p++; break; }
        errorAt(l, "`define %s: bad formal argument list", name.c_str()); restOfLine(in); return;
      }
    }
    // 본문: 줄 끝의 \ 로 이어진다. 한 줄 주석은 제거한다.
    string b; bool str = false;
    while (in.p < in.s.size()) {
      char c = in.s[in.p], n = in.p + 1 < in.s.size() ? in.s[in.p + 1] : 0;
      if (c == '\n') break;
      if (c == '\\' && n == '\n') { in.p += 2; in.line++; put('\n'); b += '\n'; continue; }
      if (c == '\\' && n == '\r' ) { in.p += 1; continue; }
      if (!str && c == '/' && n == '/') {
        while (in.p < in.s.size() && in.s[in.p] != '\n') { if (in.s[in.p] == '\\' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '\n') break; in.p++; }
        continue;
      }
      if (!str && c == '/' && n == '*') { skipBlock(in); b += ' '; continue; }
      if (!str && c == '`' && n == '"') { b += "`\""; in.p += 2; continue; }
      if (c == '\x01' || c == '\x02' || c == '\x03') { b += c == '\x01' ? "`\"" : c == '\x02' ? "`\\`\"" : "``"; in.p++; continue; }
      if (!str && c == '`' && n == '\\' && in.p + 3 < in.s.size() && in.s[in.p + 2] == '`' && in.s[in.p + 3] == '"') { b += "`\\`\""; in.p += 4; continue; }
      if (str && c == '\\' && n) { b += c; b += n; in.p += 2; continue; }
      if (c == '"') str = !str;
      b += c; in.p++;
    }
    size_t s0 = b.find_first_not_of(" \t"); b = s0 == string::npos ? "" : b.substr(s0);
    while (!b.empty() && (b.back() == ' ' || b.back() == '\t')) b.pop_back();
    m.body = b;
    macros[name] = std::move(m);
  }
  static string trim(const string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((u8)s[a])) a++;
    while (b > a && isspace((u8)s[b - 1])) b--;
    return s.substr(a, b - a);
  }
  void ws(In& in) {   // 공백, 줄바꿈, 주석을 건너뛴다
    for (;;) {
      skipSp(in, true);
      if (in.p + 1 < in.s.size() && in.s[in.p] == '/' && in.s[in.p + 1] == '/') { while (in.p < in.s.size() && in.s[in.p] != '\n') in.p++; continue; }
      if (in.p + 1 < in.s.size() && in.s[in.p] == '/' && in.s[in.p + 1] == '*') { skipBlock(in); continue; }
      return;
    }
  }
  // 매크로 실인자 하나를 읽는다. 깊이 0의 ',' 또는 ')' 에서 멈춘다.
  string argText(In& in) {
    string r; vector<char> stk; SrcLoc l = loc();
    for (;;) {
      if (in.p >= in.s.size()) { errorAt(l, "unterminated macro argument list"); return r; }
      char c = in.s[in.p];
      if (stk.empty() && (c == ',' || c == ')')) return r;
      if (c == '"') {
        r += c; in.p++;
        while (in.p < in.s.size() && in.s[in.p] != '"') {
          if (in.s[in.p] == '\n') { in.line++; put('\n'); }
          if (in.s[in.p] == '\\' && in.p + 1 < in.s.size()) { r += in.s[in.p++]; if (in.s[in.p] == '\n') { in.line++; put('\n'); } }
          r += in.s[in.p++];
        }
        if (in.p < in.s.size()) { r += '"'; in.p++; }
        continue;
      }
      if (c == '`' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '"') { r += "`\""; in.p += 2; continue; }
      if (c == '\\' && in.p + 1 < in.s.size() && !isspace((u8)in.s[in.p + 1])) { while (in.p < in.s.size() && !isspace((u8)in.s[in.p])) r += in.s[in.p++]; continue; }
      if (c == '/' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '/') { while (in.p < in.s.size() && in.s[in.p] != '\n') in.p++; continue; }
      if (c == '/' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '*') { skipBlock(in); r += ' '; continue; }
      if (c == '(' || c == '[' || c == '{') stk.push_back(c);
      if (c == ')' || c == ']' || c == '}') { if (!stk.empty()) stk.pop_back(); }
      if (c == '\n') { in.line++; put('\n'); }
      r += c; in.p++;
    }
  }

  void expand(const string& name, const Macro& m, SrcLoc l) {
    vector<string> act;
    if (m.hasArgs) {
      top();
      In* in = st.empty() ? nullptr : &st.back();
      if (in) ws(*in);
      while (in && in->p >= in->s.size() && st.size() > 1 && in->mac) { popIn(); in = &st.back(); ws(*in); }
      if (!in || in->p >= in->s.size() || in->s[in->p] != '(') { errorAt(l, "macro `%s requires arguments", name.c_str()); return; }
      in->p++;
      for (;;) {
        act.push_back(trim(argText(*in)));
        if (in->p >= in->s.size()) return;
        if (in->s[in->p++] == ')') break;
      }
      if (act.size() == 1 && act[0].empty() && m.args.empty()) act.clear();
      if (act.size() > m.args.size()) { errorAt(l, "macro `%s: too many arguments", name.c_str()); return; }
      for (size_t i = 0; i < m.args.size(); i++) {
        if (i >= act.size()) {
          if (!m.defs[i].first) { errorAt(l, "macro `%s: missing argument '%s'", name.c_str(), m.args[i].c_str()); return; }
          act.push_back(m.defs[i].second);
        } else if (act[i].empty() && m.defs[i].first) act[i] = m.defs[i].second;
      }
    }
    int depth = 0;
    for (auto& i : st) if (i.mac && i.macName == name) depth++;
    if (depth > 100 || st.size() > 2000) { errorAt(l, "recursive macro expansion of `%s", name.c_str()); return; }
    // 치환. `" -> \x01, `\`" -> \x02, `` 는 제거
    const string& b = m.body; string r; r.reserve(b.size() + 64);
    bool str = false;
    for (size_t i = 0; i < b.size();) {
      char c = b[i];
      if (!str && c == '`' && i + 1 < b.size()) {
        if (b[i + 1] == '`') { r += '\x03'; i += 2; continue; }   // 폭 없는 구분자
        if (b[i + 1] == '"') { r += '\x01'; i += 2; continue; }
        if (b[i + 1] == '\\' && i + 3 < b.size() && b[i + 2] == '`' && b[i + 3] == '"') { r += '\x02'; i += 4; continue; }
      }
      if (str) { if (c == '\\' && i + 1 < b.size()) { r += c; r += b[i + 1]; i += 2; continue; } if (c == '"') str = false; r += c; i++; continue; }
      if (c == '"') { str = true; r += c; i++; continue; }
      if (isId0(c) && (i == 0 || !isId(b[i - 1]) || (i >= 2 && b[i - 1] == '`' && b[i - 2] == '`'))) {
        size_t j = i; while (j < b.size() && isId(b[j])) j++;
        string id = b.substr(i, j - i); bool hit = false;
        if (m.hasArgs && !(i > 0 && b[i - 1] == '`' && !(i >= 2 && b[i - 2] == '`')))
          for (size_t k = 0; k < m.args.size(); k++) if (m.args[k] == id) { r += act[k]; hit = true; break; }
        if (!hit) r += id;
        i = j; continue;
      }
      if (isId(c)) { while (i < b.size() && isId(b[i])) r += b[i++]; continue; }
      r += c; i++;
    }
    In n; n.s = std::move(r); n.mac = &m; n.macName = name;
    st.push_back(std::move(n)); seg();
  }

  // `ifdef 조건: 이름 하나 또는 괄호식(1800-2023)
  bool condExpr(In& in) {
    skipSp(in);
    if (in.p < in.s.size() && in.s[in.p] == '(') {
      std::function<bool()> orE, andE, un;
      auto sk = [&] { skipSp(in, true); };
      un = [&]() -> bool {
        sk();
        if (in.p >= in.s.size()) return false;
        if (in.s[in.p] == '!') { in.p++; return !un(); }
        if (in.s[in.p] == '(') { in.p++; bool v = orE(); sk(); if (in.p < in.s.size() && in.s[in.p] == ')') in.p++; else errorAt(loc(), "`ifdef: ')' expected"); return v; }
        string n = ident(in);
        if (n.empty()) { errorAt(loc(), "`ifdef: macro name expected"); in.p++; }
        return defined(n);
      };
      andE = [&] { bool v = un(); for (;;) { sk(); if (in.s.compare(in.p, 2, "&&") == 0) { in.p += 2; bool w = un(); v = v && w; } else return v; } };
      orE = [&] { bool v = andE(); for (;;) { sk();
        if (in.s.compare(in.p, 2, "||") == 0) { in.p += 2; bool w = andE(); v = v || w; }
        else if (in.s.compare(in.p, 3, "<->") == 0) { in.p += 3; bool w = andE(); v = v == w; }
        else if (in.s.compare(in.p, 2, "->") == 0) { in.p += 2; bool w = orE(); v = !v || w; }
        else return v; } };
      return un();
    }
    string n = pasted(in);
    if (n.empty()) { errorAt(loc(), "`ifdef: macro name expected"); return false; }
    return defined(n);
  }
  bool defined(const string& n) { return macros.count(n) || n == "__FILE__" || n == "__LINE__"; }

  void doInclude(In& in) {
    SrcLoc l = loc();
    skipSp(in);
    string fn; 
    if (in.p < in.s.size() && in.s[in.p] == '`') {   // 매크로로 주어진 파일 이름
      in.p++; string n = ident(in); auto it = macros.find(n);
      if (it == macros.end()) { errorAt(l, "`include: undefined macro `%s", n.c_str()); return; }
      string save; save.swap(out.text); auto segs = out.segs; size_t lvl = st.size();
      expand(n, it->second, l);
      while (st.size() > lvl) { if (st.back().p >= st.back().s.size()) { popIn(); continue; } step(); }
      string t = trim(out.text); out.text.swap(save); out.segs = segs; 
      if (t.size() >= 2 && (t[0] == '"' || t[0] == '<')) fn = t.substr(1, t.size() - 2);
    } else if (in.p < in.s.size() && (in.s[in.p] == '"' || in.s[in.p] == '<')) {
      char e = in.s[in.p] == '"' ? '"' : '>'; in.p++;
      while (in.p < in.s.size() && in.s[in.p] != e && in.s[in.p] != '\n') fn += in.s[in.p++];
      if (in.p < in.s.size() && in.s[in.p] == e) in.p++; else { errorAt(l, "`include: unterminated file name"); return; }
    }
    if (fn.empty()) { errorAt(l, "`include: file name expected"); restOfLine(in); return; }
    string s, path = fn; bool ok = false;
    if (fn[0] == '/') ok = readFile(fn, s);
    else {
      const string& cur = fileName(l.file); size_t sl = cur.rfind('/');
      vector<string> dirs = opt.incdirs; dirs.insert(dirs.begin(), sl == string::npos ? "." : cur.substr(0, sl)); dirs.push_back(".");
      for (auto& d : dirs) { path = d + "/" + fn; if ((ok = readFile(path, s))) break; }
    }
    if (!ok) { errorAt(l, "cannot open include file \"%s\"", fn.c_str()); return; }
    if (st.size() > 200) fatalAt(l, "`include nesting too deep");
    string rest = trim(restOfLine(in));
    (void)rest;
    In n; n.s = std::move(s); n.file = fileId(path); n.line = 1;
    put('\n'); st.push_back(std::move(n)); seg();
  }

  void directive() {
    In& in = st.back(); SrcLoc l = loc();
    in.p++;
    string n;
    if (in.mac) {   // `a``b 는 먼저 붙인 이름으로, 없으면 앞부분만으로 찾는다
      size_t q = in.p; string full; size_t firstEnd = 0; string first;
      while (q < in.s.size() && (isId(in.s[q]) || in.s[q] == '\x03')) { if (in.s[q] == '\x03') { if (!firstEnd) { firstEnd = q; first = full; } } else full += in.s[q]; q++; }
      if (firstEnd && !first.empty()) { if (macros.count(full)) { n = full; in.p = q; } else { n = first; in.p = firstEnd; } }
    }
    if (n.empty()) n = ident(in);
    if (n.empty()) {
      if (active()) { errorAt(l, "stray '`' character"); }
      return;
    }
    if (n == "ifdef" || n == "ifndef") {
      bool pa = active(), v = condExpr(in); if (n == "ifndef") v = !v;
      conds.push_back({pa && v, v, pa, false, l}); return;
    }
    if (n == "elsif" || n == "else") {
      if (conds.empty()) { errorAt(l, "`%s without `ifdef", n.c_str()); return; }
      if (conds.back().sawElse) errorAt(l, "`%s after `else", n.c_str());
      bool v = n == "else" ? true : condExpr(in); Cond& c = conds.back();
      if (n == "else") c.sawElse = true;
      c.active = c.parentActive && !c.taken && v; c.taken |= v; return;
    }
    if (n == "endif") { if (conds.empty()) errorAt(l, "`endif without `ifdef"); else conds.pop_back(); return; }
    if (!active()) { if (n == "define") { while (in.p < in.s.size() && in.s[in.p] != '\n') { if (in.s[in.p] == '\\' && in.p + 1 < in.s.size() && in.s[in.p + 1] == '\n') { in.p++; in.line++; put('\n'); } in.p++; } } return; }
    if (n == "define") return doDefine(in);
    if (n == "undef") {
      skipSp(in); string m = ident(in);
      if (m.empty()) errorAt(l, "`undef: macro name expected");
      // 확장 중인 매크로 본문은 st에 복사되어 있으므로 지워도 안전하다
      for (auto& i : st) if (i.mac && i.macName == m) i.mac = &dummy;
      macros.erase(m); return;
    }
    if (n == "undefineall") { for (auto& i : st) if (i.mac) i.mac = &dummy; macros.clear(); return; }
    if (n == "include") return doInclude(in);
    if (n == "__FILE__") { for (char c : "\"" + fileName(l.file) + "\"") put(c); return; }
    if (n == "__LINE__") { for (char c : std::to_string(l.line)) put(c); return; }
    if (n == "line") {
      string r = restOfLine(in), f; int ln = 0, lv = -1; size_t q0 = r.find('"'), q1 = q0 == string::npos ? q0 : r.find('"', q0 + 1);
      if (q1 != string::npos) { f = r.substr(q0 + 1, q1 - q0 - 1); if (sscanf(r.c_str(), " %d", &ln) != 1) ln = -1; if (sscanf(r.c_str() + q1 + 1, " %d", &lv) != 1) lv = -1; }
      if (lv < 0 || lv > 2 || ln < 0) { errorAt(l, "malformed `line directive"); return; }
      in.file = fileId(f); in.line = ln ? ln - 1 : 0; seg(); return;
    }
    static const std::unordered_set<string> toLexer = {"timescale", "default_nettype", "resetall", "celldefine", "endcelldefine", "begin_keywords", "end_keywords",
      "unconnected_drive", "nounconnected_drive"};
    if (n == "pragma" || n == "protect" || n == "endprotect" || n == "delay_mode_path" || n == "delay_mode_distributed" || n == "delay_mode_unit" || n == "delay_mode_zero" ||
        n == "default_decay_time" || n == "default_trireg_strength" || n == "suppress_faults" || n == "nosuppress_faults" || n == "enable_portfaults" || n == "disable_portfaults" ||
        n == "uselib" || n == "accelerate" || n == "noaccelerate" || n == "protected" || n == "endprotected" || n == "expand_vectornets" || n == "noexpand_vectornets" || n == "autoexpand_vectornets" || n == "remove_gatenames" || n == "noremove_gatenames" || n == "remove_netnames" || n == "noremove_netnames") {
      if (!macros.count(n)) {
        if (n == "pragma" || n == "uselib" || n == "default_decay_time" || n == "default_trireg_strength") { string r = trim(restOfLine(in)); if (n == "pragma" && r.empty()) errorAt(l, "`pragma: name expected"); }
        return; }
    }
    if (toLexer.count(n)) {
      put('`'); for (char c : n) put(c);
      if (n == "timescale" || n == "default_nettype" || n == "begin_keywords" || n == "unconnected_drive") {
        // 인자는 다음 줄에 있을 수도 있고 매크로일 수도 있어서 lexer가 토큰 단위로 읽는다
      }
      put(' '); return;
    }
    auto it = macros.find(n);
    if (it == macros.end()) { warnAt(l, "macro `%s is undefined (assumed empty)", n.c_str()); return; }
    expand(n, it->second, l);
  }
  Macro dummy;

  void step() {
    In& in = st.back();
    char c = in.s[in.p], n = in.p + 1 < in.s.size() ? in.s[in.p + 1] : 0;
    bool act = active();
    if (strMode) {   // `" ... `" 문자열 조립 중
      if (c == '\x01') { strMode = 0; put('"'); in.p++; return; }
      if (c == '\x02') { put('\\'); put('"'); in.p++; return; }
      if (c == '\x03') { in.p++; return; }
      if (c == '`' && (isId0(n) || n == '\\')) { directive(); return; }
      if (c == '"') { put('\\'); put('"'); in.p++; return; }
      if (c == '\\' && n == '"') { put(c); put(n); in.p += 2; return; }
      if (c == '\n') { put(' '); in.p++; return; }
      put(c); in.p++; return;
    }
    if (c == '\x01') { strMode = 1; if (act) put('"'); in.p++; return; }
    if (c == '\x02') { put('\\'); put('"'); in.p++; return; }
    if (c == '\x03') { in.p++; return; }
    if (c == '`') { if (n == '`') { in.p += 2; return; } if (n == '"') { if (act) put('"'); in.p += 2; return; } directive(); return; }
    if (c == '/' && n == '/') { while (in.p < in.s.size() && in.s[in.p] != '\n') in.p++; return; }
    if (c == '/' && n == '*') { if (act) put(' '); skipBlock(in); if (!act) {} return; }
    if (c == '\n') { put('\n'); in.p++; if (!in.mac) in.line++; return; }
    if (!act) { 
      if (c == '"') { in.p++; while (in.p < in.s.size() && in.s[in.p] != '"' && in.s[in.p] != '\n') { if (in.s[in.p] == '\\' && in.p + 1 < in.s.size() && in.s[in.p + 1] != '\n') in.p++; in.p++; } if (in.p < in.s.size() && in.s[in.p] == '"') in.p++; return; }
      in.p++; return; }
    if (c == '"') {
      SrcLoc l = loc();
      // """ 삼중 따옴표 문자열 (1800-2023)
      if (in.s.compare(in.p, 3, "\"\"\"") == 0 && opt.gen >= 2023) {
        in.p += 3; put('"');
        while (in.p < in.s.size() && in.s.compare(in.p, 3, "\"\"\"") != 0) {
          char d = in.s[in.p];
          if (d == '\\' && in.p + 1 < in.s.size()) { put(d); put(in.s[in.p + 1]); in.p += 2; continue; }
          if (d == '\n') { put('\\'); put('n'); if (!in.mac) in.line++; in.p++; continue; }
          if (d == '"') put('\\');
          put(d); in.p++;
        }
        in.p += 3; put('"'); return;
      }
      put(c); in.p++;
      while (in.p < in.s.size()) {
        char d = in.s[in.p];
        if (d == '\\' && in.p + 1 < in.s.size()) {
          put(d); in.p++; char e = in.s[in.p];
          if (e == '\n' && !in.mac) in.line++;
          put(e); in.p++; continue; }
        if (d == '\n') { errorAt(l, "unterminated string"); return; }
        if (d == '\x02') { put('\\'); put('"'); in.p++; continue; }
        put(d); in.p++;
        if (d == '"') return;
      }
      errorAt(l, "unterminated string"); return;
    }
    if (c == '\\' && !isspace((u8)n)) { while (in.p < in.s.size() && !isspace((u8)in.s[in.p])) put(in.s[in.p++]); put(' '); return; }
    if (isId(c)) { while (in.p < in.s.size() && isId(in.s[in.p])) put(in.s[in.p++]); return; }
    if (c == '\\' && isspace((u8)n)) { in.p++; return; }
    put(c); in.p++;
  }

  void file(const string& fn) {
    In n;
    if (!readFile(fn, n.s)) { fprintf(stderr, "error: cannot open file \"%s\"\n", fn.c_str()); diag.errors++; return; }
    n.file = fileId(fn); n.line = 1;
    st.push_back(std::move(n)); seg();
    while (top()) step();
    if (strMode) strMode = 0;
    if (!conds.empty()) { errorAt(conds.back().loc, "missing `endif"); conds.clear(); }
  }
};
Preproc* gPre;
}  // namespace

PreOut preprocess(const vector<string>& files, bool fresh) {
  if (fresh) { delete gPre; gPre = nullptr; }
  if (!gPre) {
    gPre = new Preproc;
    gPre->defineSimple("SAMVERILOGSIM", "1");
    if (opt.gen >= 2005) {
      const char* cov[][2] = {{"SV_COV_START", "0"}, {"SV_COV_STOP", "1"}, {"SV_COV_RESET", "2"}, {"SV_COV_CHECK", "3"}, {"SV_COV_MODULE", "10"}, {"SV_COV_HIER", "11"},
        {"SV_COV_ASSERTION", "20"}, {"SV_COV_FSM_STATE", "21"}, {"SV_COV_STATEMENT", "22"}, {"SV_COV_TOGGLE", "23"}, {"SV_COV_OVERFLOW", "-2"}, {"SV_COV_ERROR", "-1"}, {"SV_COV_NOCOV", "0"}, {"SV_COV_OK", "1"}, {"SV_COV_PARTIAL", "2"}};
      for (auto& c : cov) gPre->defineSimple(c[0], c[1]);
    }
    for (auto& d : opt.defines) gPre->defineSimple(d.first, d.second);
  }
  gPre->out = {};
  for (auto& f : files) gPre->file(f);
  return std::move(gPre->out);
}
