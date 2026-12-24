// 전처리된 텍스트를 토큰열로 바꾼다.
#include <algorithm>
#include "token.h"

static const char* const kNames[] = {
  "end of file", "identifier", "system identifier", "number", "real number", "time literal", "string",
#define X(n, s) s,
  PUNCTS(X)
#undef X
#define X(k) #k,
  KEYWORDS_1995(X) KEYWORDS_2001(X) KEYWORDS_2001C(X) KEYWORDS_2005(X) KEYWORDS_SV2005(X) KEYWORDS_2009(X) KEYWORDS_2012(X)
#undef X
  "directive"};
const char* tokName(T t) { return kNames[(int)t]; }

namespace {
struct KwInfo { T t; int since; bool cfg; };
const std::unordered_map<std::string_view, KwInfo>& keywords() {
  static std::unordered_map<std::string_view, KwInfo> m;
  if (m.empty()) {
#define X(k) m[#k] = {T::kw_##k, V, C};
#define V 1995
#define C false
    KEYWORDS_1995(X)
#undef V
#define V 2001
    KEYWORDS_2001(X)
#undef C
#define C true
    KEYWORDS_2001C(X)
#undef C
#define C false
#undef V
#define V 2005
    KEYWORDS_2005(X)
#undef V
#define V 2006
    KEYWORDS_SV2005(X)
#undef V
#define V 2009
    KEYWORDS_2009(X)
#undef V
#define V 2012
    KEYWORDS_2012(X)
#undef V
#undef C
#undef X
  }
  return m;
}
struct PunctTab {
  vector<std::pair<const char*, T>> by[256];
  PunctTab() {
#define X(n, s) by[(u8)s[0]].push_back({s, T::n});
    PUNCTS(X)
#undef X
    for (auto& v : by) std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return strlen(a.first) > strlen(b.first); });
  }
};
}  // namespace


vector<Token> lex(const PreOut& in) {
  static PunctTab puncts;
  static vector<std::pair<int, bool>> kwStack;   // `begin_keywords (세대, noconfig)
  auto& kws = keywords();
  const string& s = in.text;
  size_t n = s.size(), i = 0, segI = 0;
  vector<Token> out; out.reserve(n / 5 + 16);
  SrcLoc cur{0, 0}; bool fixed = false; size_t nextSeg = in.segs.empty() ? n + 1 : in.segs[0].pos;
  auto adv = [&](size_t to) {   // 위치를 to까지 옮기면서 줄 번호 갱신
    while (i < to) {
      while (i >= nextSeg) { cur = {in.segs[segI].file, in.segs[segI].line}; fixed = in.segs[segI].fixed; segI++; nextSeg = segI < in.segs.size() ? in.segs[segI].pos : n + 1; }
      if (s[i] == '\n' && !fixed) cur.line++;
      i++;
    }
    while (i >= nextSeg) { cur = {in.segs[segI].file, in.segs[segI].line}; fixed = in.segs[segI].fixed; segI++; nextSeg = segI < in.segs.size() ? in.segs[segI].pos : n + 1; }
  };
  adv(0);
  auto isId0 = [](char c) { return isalpha((u8)c) || c == '_'; };
  auto isId = [](char c) { return isalnum((u8)c) || c == '_' || c == '$'; };
  int gen = opt.gen == 2005 ? 2005 : opt.gen;
  auto curGen = [&]() { return kwStack.empty() ? std::pair<int, bool>{gen, false} : kwStack.back(); };
  bool space = true;
  auto push = [&](T k, Atom text, size_t end) { Token t; t.k = k; t.loc = cur; t.text = text; t.spaceBefore = space; out.push_back(t); adv(end); space = false; };

  bool inAttr = false; size_t attrAt = 0; SrcLoc attrLoc; vector<std::pair<size_t, vector<Token>*>> attrs;
  while (i < n) {
    char c = s[i];
    if (isspace((u8)c)) { adv(i + 1); space = true; continue; }
    if (inAttr && c == '*' && i + 1 < n && s[i + 1] == ')') {   // 속성의 끝: 토큰 열에서 빼내 다음 토큰에 붙인다
      if (attrs.empty() || attrs.back().first != attrAt) attrs.push_back({attrAt, new vector<Token>}); else { Token m; m.k = T::Comma; m.loc = cur; attrs.back().second->push_back(m); }
      if (out.size() == attrAt) errorAt(cur, "empty attribute"); auto* v = attrs.back().second; v->insert(v->end(), out.begin() + (long)attrAt, out.end()); out.resize(attrAt); inAttr = false; adv(i + 2); space = true; continue; }
    if (c == '/' && i + 1 < n && s[i + 1] == '/') { size_t j = s.find('\n', i); adv(j == string::npos ? n : j); space = true; continue; }
    if (c == '/' && i + 1 < n && s[i + 1] == '*') { size_t j = s.find("*/", i + 2); adv(j == string::npos ? n : j + 2); space = true; continue; }
    if (isId0(c)) {
      size_t j = i; while (j < n && isId(s[j])) j++;
      std::string_view w(&s[i], j - i);
      auto it = kws.find(w); auto [g, nocfg] = curGen();
      if (it != kws.end() && (it->second.since <= g || (it->second.t == T::kw_logic && g == 2005 && kwStack.empty())) && !(it->second.cfg && nocfg)) push(it->second.t, intern(w), j);
      else push(T::Ident, intern(w), j);
      continue;
    }
    if (c == '\\') {
      size_t j = i + 1; while (j < n && !isspace((u8)s[j])) j++;
      if (j == i + 1) { errorAt(cur, "stray '\\' character"); adv(j); continue; }
      push(T::Ident, intern(std::string_view(&s[i + 1], j - i - 1)), j); out.back().escaped = true; continue;
    }
    if (c == '$') {
      size_t j = i + 1; while (j < n && isId(s[j])) j++;
      if (j > i + 1) { push(T::SysIdent, intern(std::string_view(&s[i], j - i)), j); continue; }
      push(T::Dollar, nullptr, i + 1); continue;
    }
    if (isdigit((u8)c)) {
      size_t j = i; while (j < n && (isdigit((u8)s[j]) || s[j] == '_')) j++;
      bool real = false; size_t k = j;
      if (k + 1 < n && s[k] == '.' && isdigit((u8)s[k + 1])) { real = true; k++; while (k < n && (isdigit((u8)s[k]) || s[k] == '_')) k++; }
      if (k < n && (s[k] == 'e' || s[k] == 'E')) {
        size_t m = k + 1; if (m < n && (s[m] == '+' || s[m] == '-')) m++;
        if (m < n && isdigit((u8)s[m])) { real = true; while (m < n && (isdigit((u8)s[m]) || s[m] == '_')) m++; k = m; }
      }
      auto strip = [](std::string_view v) { string r; for (char x : v) if (x != '_') r += x; return r; };
      // 시간 단위 접미사
      static const char* units[] = {"fs", "ps", "ns", "us", "ms", "s"};
      if (curGen().first > 2005)
        for (auto u : units) { size_t L = strlen(u); if (s.compare(k, L, u) == 0 && !(k + L < n && isId(s[k + L]))) {
          string num = strip({&s[i], k - i}); push(T::Time, intern(num), k + L); out.back().aux = intern(u); goto next; } }
      if (curGen().first > 2005 && s.compare(k, 4, "step") == 0 && !(k + 4 < n && isId(s[k + 4]))) { push(T::Time, intern("1"), k + 4); out.back().aux = intern("step"); goto next; }
      if (real) { push(T::Real, intern(strip({&s[i], k - i})), k); continue; }
      {
        size_t m = j; while (m < n && isspace((u8)s[m])) m++;
        if (m + 1 < n && s[m] == '\'' && !(m > j && !out.empty() && out.back().k == T::Hash)) {   // "#1 'h0" 은 지연값과 수로 나뉜다
          size_t q = m + 1; bool sg = false; if (q < n && (s[q] == 's' || s[q] == 'S')) { sg = true; q++; }
          char b = q < n ? tolower(s[q]) : 0;
          if (b == 'b' || b == 'o' || b == 'd' || b == 'h') {
            q++; while (q < n && isspace((u8)s[q])) q++;
            size_t d0 = q; while (q < n && (isalnum((u8)s[q]) || s[q] == '_' || s[q] == '?')) q++;
            string t = "'"; if (sg) t += 's'; t += b; t += strip({&s[d0], q - d0});
            string sz = strip({&s[i], j - i});
            push(T::Number, intern(t), q); out.back().aux = intern(sz); continue;
          }
        }
      }
      push(T::Number, intern(strip({&s[i], j - i})), j); continue;
    }
    if (c == '\'') {
      size_t q = i + 1; bool sg = false; if (q < n && (s[q] == 's' || s[q] == 'S')) { sg = true; q++; }
      char b = q < n ? tolower(s[q]) : 0;
      if (b == 'b' || b == 'o' || b == 'd' || b == 'h') {
        q++; while (q < n && isspace((u8)s[q])) q++;
        size_t d0 = q; while (q < n && (isalnum((u8)s[q]) || s[q] == '_' || s[q] == '?')) q++;
        string t = "'"; if (sg) t += 's'; t += b; for (size_t k = d0; k < q; k++) if (s[k] != '_') t += s[k];
        push(T::Number, intern(t), q); continue;
      }
      if (!sg && i + 1 < n && strchr("01xXzZ?", s[i + 1]) && !(i + 2 < n && isId(s[i + 2]))) {
        string t = "'"; t += (char)tolower(s[i + 1] == '?' ? 'z' : s[i + 1]); push(T::Number, intern(t), i + 2); continue;
      }
      // '{ 사이 공백 허용
      size_t m = i + 1; while (m < n && isspace((u8)s[m])) m++;
      if (m < n && s[m] == '{') { push(T::AposLBrace, nullptr, m + 1); continue; }
      push(T::Apos, nullptr, i + 1); continue;
    }
    if (c == '"') {
      string v; size_t j = i + 1;
      while (j < n && s[j] != '"') {
        if (s[j] == '\\' && j + 1 < n) {
          char d = s[j + 1]; j += 2;
          switch (d) {
            case 'n': v += '\n'; break; case 't': v += '\t'; break; case '\\': v += '\\'; break; case '"': v += '"'; break;
            case 'v': v += '\v'; break; case 'f': v += '\f'; break; case 'a': v += '\a'; break; case '\n': break;
            case 'x': { int x = 0, k = 0; while (k < 2 && j < n && isxdigit((u8)s[j])) { x = x * 16 + (isdigit((u8)s[j]) ? s[j] - '0' : tolower(s[j]) - 'a' + 10); j++; k++; } if (k) v += (char)x; else v += 'x'; break; }
            default:
              if (d >= '0' && d <= '7') { int x = d - '0', k = 1; while (k < 3 && j < n && s[j] >= '0' && s[j] <= '7') { x = x * 8 + s[j++] - '0'; k++; } if (x > 255) warnAt(cur, "octal escape out of range"); v += (char)x; }
              else v += d;
          }
        } else v += s[j++];
      }
      push(T::String, intern(v), std::min(n, j + 1)); continue;
    }
    if (c == '`') {   // lexer가 처리하는 지시어
      size_t j = i + 1; while (j < n && isId(s[j])) j++;
      string d = s.substr(i + 1, j - i - 1); SrcLoc l = cur;
      if (d == "timescale") {
        size_t e = j; int cnt = 0; string a;   // "1ns / 1ps" 형태를 직접 읽는다
        while (e < n && cnt < 2) {
          while (e < n && isspace((u8)s[e])) e++;
          size_t f = e; while (f < n && isalnum((u8)s[f])) f++;
          size_t g = f; while (g < n && (s[g] == ' ' || s[g] == '\t' || s[g] == '\n')) g++;
          size_t h = g; while (h < n && isalpha((u8)s[h])) h++;
          string num = s.substr(e, f - e), un = s.substr(g, h - g);
          if (!num.empty() && isdigit((u8)num[0]) && !isalpha((u8)num.back()) && (un == "s" || un == "ms" || un == "us" || un == "ns" || un == "ps" || un == "fs")) { a += num + un; e = h; }
          else { a += num; e = f; }
          cnt++;
          if (cnt == 1) { while (e < n && isspace((u8)s[e])) e++; if (e < n && s[e] == '/') { a += '/'; e++; } else break; }
        }
        push(T::Directive, intern("timescale"), e); out.back().aux = intern(a); continue;
      }
      if (d == "default_nettype" || d == "unconnected_drive") {
        size_t e = j; while (e < n && isspace((u8)s[e])) e++;
        size_t f = e; while (f < n && isId(s[f])) f++;
        push(T::Directive, intern(d), f); out.back().aux = intern(s.substr(e, f - e)); continue;
      }
      if (d == "begin_keywords") {
        size_t e = s.find('"', j), f = e == string::npos ? e : s.find('"', e + 1);
        if (f == string::npos) { errorAt(l, "`begin_keywords: version string expected"); adv(j); continue; }
        string v = s.substr(e + 1, f - e - 1); int g = 0; bool nc = false;
        if (v == "1364-1995") g = 1995; else if (v == "1364-2001") g = 2001; else if (v == "1364-2001-noconfig") { g = 2001; nc = true; }
        else if (v == "1364-2005") g = 2005; else if (v == "1800-2005") g = 2006; else if (v == "1800-2009") g = 2009;
        else if (v == "1800-2012") g = 2012; else if (v == "1800-2017") g = 2017; else if (v == "1800-2023") g = 2023;
        else errorAt(l, "`begin_keywords: unknown version \"%s\"", v.c_str());
        if (g) kwStack.push_back({g, nc});
        adv(f + 1); continue;
      }
      if (d == "end_keywords") { if (kwStack.empty()) errorAt(l, "`end_keywords without `begin_keywords"); else kwStack.pop_back(); adv(j); continue; }
      push(T::Directive, intern(d), j); continue;
    }
    if (!inAttr && c == '(' && i + 1 < n && s[i + 1] == '*') {
      size_t j = i + 2; while (j < n && isspace((u8)s[j])) j++;
      if (j < n && s[j] == ')') { push(T::ParenStarParen, nullptr, j + 1); continue; }
      inAttr = true; attrAt = out.size(); attrLoc = cur; adv(i + 2); space = true; continue;
    }
    {
      bool hit = false;
      if (s.compare(i, 2, "^~") == 0) { push(T::Xnor, nullptr, i + 2); continue; }
      for (auto& [str, t] : puncts.by[(u8)c]) {
        size_t L = strlen(str);
        if (s.compare(i, L, str) == 0) {
          if (t == T::ParenStarParen || t == T::Apos || t == T::AposLBrace) continue;
          push(t, nullptr, i + L); hit = true; break;
        }
      }
      if (!hit) { errorAt(cur, "unexpected character '%c' (0x%02x)", isprint((u8)c) ? c : '?', (u8)c); adv(i + 1); }
    }
  next:;
  }
  if (inAttr) { errorAt(attrLoc, "unterminated attribute"); out.resize(attrAt); }
  Token e; e.loc = cur; out.push_back(e); out.push_back(e); out.push_back(e);
  for (auto& [k, v] : attrs) out[k].attr = v;
  return out;
}
