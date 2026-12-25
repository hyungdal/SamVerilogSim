// specify 블록의 모듈 경로 지연(IEEE 1800-2017 30장)과 $sdf_annotate(32장). -gspecify일 때만 동작한다
#include <cmath>
#include <fstream>
#include <sstream>
#include "net.h"
#include "sys.h"
using namespace ast;

// ---------------------------------------------------------------- 경로
// 전이 번호와 상태 번호는 net.h의 EDGE
struct Term { Atom name = nullptr; bool sel = false; i64 idx = 0; u32 w = 1; const Type* ty = nullptr; u32 off = 0; };   // 단자. sel: 비트 하나를 고름(idx는 선언한 번호), off: 포트 안의 위치
struct PathSrc : Waiter {   // 입력 단자 하나에서 출력 비트 [dl +: dw]로 가는 경로
  u64 wake = 0, d[12]; Ex* cond = nullptr; string key; bool ifnone = false; u8 edge = 0; Term s, t; u32 dl = 0, dw = 1; Dep dep; vector<PathSrc*> rivals; SrcLoc loc;
  void fire() override { wake = sim.now + 1; }   // 0은 아직 바뀐 적이 없음
  bool on() const { V2 v = cond->ev(nullptr); return (v.a | v.b) & 1; }   // x와 z는 참으로 본다(30.4.4.1)
  bool active() const { if (ifnone) { for (auto* r : rivals) if (r->on()) return false; return true; } return !cond || on(); }
};
struct ModPath {   // 출력 포트 하나로 오는 모든 경로
  Symbol* port = nullptr; vector<PathSrc*> src;
  u64 at(u32 bit, int o, int n) const {   // 출력이 바뀔 시각. 가장 최근에 바뀐 입력의 경로 중 가장 짧은 지연(30.5.3)
    bool any = false; u64 wk = 0, best = 0; int k = EDGE[o][n];
    for (auto* s : src) { if (bit < s->dl || bit >= s->dl + s->dw || (any && s->wake < wk) || !s->active()) continue; if (!any || s->wake > wk) { any = true; wk = s->wake; best = s->d[k]; } else best = std::min(best, s->d[k]); }
    return any ? std::max(sim.now, (wk ? wk - 1 : 0) + best) : sim.now; }
};
struct MpDrv : Runnable {   // 드라이버 하나의 값을 경로 지연만큼 늦춰 출력에 넣는다. 지연보다 짧은 펄스는 사라진다(30.7)
  // cur: 드라이버의 값, out: 내보낸 값, pend: at에 내보낼 값. base*: 이 시각에 처음 바뀌기 전의 상태(지연 없는 글리치를 무시하려고 둔다)
  struct B { u8 cur, out, pend = 0, base = 0, bpend = 0; bool has = false, bhas = false; u64 at = 0, bat = 0, bt = ~0ull; };
  CaTarget t; bool iv = false; ModPath* mp = nullptr; u32 lsb = 0; vector<B> b; vector<u64> times;
  static int st(V2 v) { return (int)(v.a & 1) | (int)(v.b & 1) << 1; }
  int logic(u8 c) const { return iv ? st(ivLogic(c)) : c; }
  void sched(u64 at) { for (u64 x : times) if (x == at) return; times.push_back(at); sim.later(this, at - sim.now); }
  void put() { if (iv) { u64 v = b[0].out; caPut(t, &v, true); return; } u64* w = WTMP(t.w); wv::zero(w, t.w); for (u32 i = 0; i < t.w; i++) if (b[i].out) wv::setBit(w, t.w, i, b[i].out & 1, b[i].out >> 1); caPut(t, w, false); }
  void recv(const u64* v) {
    u64 now = sim.now; for (u32 i = 0; i < b.size(); i++) {
      u8 n = iv ? (u8)v[0] : (u8)st(wv::bit(v, t.w, i)); B& q = b[i]; if (n == q.cur) continue;
      if (q.bt != now) { q.bt = now; q.base = q.cur; q.bhas = q.has; q.bpend = q.pend; q.bat = q.at; } q.cur = n;
      if (n == q.base) { q.has = q.bhas; q.pend = q.bpend; q.at = q.bat; if (q.has) sched(std::max(q.at, now)); continue; }
      q.has = false; if (n == q.out) continue; q.has = true; q.pend = n; q.at = mp->at(lsb + i, logic(q.base), logic(n)); sched(q.at); } }
  void run() override { std::erase(times, sim.now); bool ch = false; for (B& q : b) if (q.has && q.at <= sim.now) { q.has = false; if (q.out != q.pend) { q.out = q.pend; ch = true; } } if (ch) put(); }
};
void mpRecv(MpDrv* m, const u64* v) { m->recv(v); }
void mpInit(MpDrv* m) { m->put(); }

static void watch(PathSrc* p) {   // 같은 신호의 즉시 전파 노드보다 먼저 알아야 하므로 목록의 맨 앞에 넣는다
  if (!p->dep.sig) return; auto& v = p->dep.sig->sens; p->dep.sig->holes = 0; std::erase_if(v, [](const Sens& e) { return !e.w; }); addDep(p->dep, p, p->edge); std::rotate(v.begin(), v.end() - 1, v.end());
}
static void fill12(u64* d, size_t n) {   // 표 30-3, 30-4: 적게 준 지연을 12개로 늘린다
  if (n == 12) return; if (n == 1) for (int i = 1; i < 6; i++) d[i] = d[0]; else if (n == 2) { d[2] = d[3] = d[0]; d[4] = d[5] = d[1]; } else if (n == 3) { u64 z = d[2]; d[3] = d[0]; d[4] = z; d[5] = d[1]; }
  d[6] = std::min(d[0], d[2]); d[7] = std::max(d[0], d[3]); d[8] = std::min(d[1], d[4]); d[9] = std::max(d[1], d[5]); d[10] = std::max(d[4], d[2]); d[11] = std::min(d[3], d[5]);
}
static string numKey(const Expr* e, bool loose) {   // 상수를 폭, 부호, 비트로 적는다. loose: 크기 없는 0과 1을 1'b0, 1'b1로 본다
  const string& t = *e->name; if (t[0] == '\'' && t.size() == 2) return t; size_t p = 0; bool sg = t[0] != '\''; char base = 'd'; if (!sg) { p = 1; if (t[p] == 's') { sg = true; p++; } base = t[p++]; } string d = t.substr(p); if (d.empty()) return "?";
  if (!e->aux) { size_t z = std::min(d.find_first_not_of('0'), d.size() - 1); string v = d.substr(z); if (loose && (v == "0" || v == "1")) return "1'b" + v; return string("'") + (sg ? "s" : "") + base + v; }
  u32 w = (u32)std::min<u64>(strtoull(e->aux->c_str(), nullptr, 10), 1u << 24); vector<u64> v(nW(w) * 2); if (!w || !parseBased(d, base, w, true, v.data())) return "?"; return std::to_string(w) + (sg ? "'sb" : "'b") + valToBin(Value::mkWide(w, v.data()));
}
string condKey(const Expr* e, bool loose) {   // 조건식이 같은지 비교하는 글. 괄호와 상수의 표기 차이만 무시한다. 이름은 "\이름 "으로 적어 다른 글과 섞이지 않는다
  if (!e) return ""; if (e->k == EK::Number && e->name) return numKey(e, loose);
  string r = e->name ? "\\" + *e->name + " " : ""; if (e->op != T::Eof) r += string("<") + tokName(e->op) + ">"; if (r.empty()) r = "#" + std::to_string((int)e->k); if (e->a.empty()) return r;
  // 0과 1의 폭이 결과를 바꾸지 않는 자리: 참·거짓으로 쓰는 곳, 첨자, 신호와 바로 비교하는 곳. ~a == 1과 ~a == 1'b1은 다르다
  auto sig = [](const Expr* x) { return x && (x->k == EK::Ident || x->k == EK::Index || x->k == EK::PartSel); }; bool eq = e->a.size() == 2 && (e->op == T::EqEq || e->op == T::NotEq || e->op == T::CaseEq || e->op == T::CaseNe), all = e->op == T::AndAnd || e->op == T::OrOr || e->op == T::Not;
  r += "("; for (size_t i = 0; i < e->a.size(); i++) r += condKey(e->a[i], all || (eq && sig(e->a[1 - i])) || (i && (e->k == EK::Index || e->k == EK::PartSel)) || (!i && e->k == EK::Cond)) + ","; return r + ")";
}
static std::unordered_map<Scope*, vector<PathSrc*>> scopePaths;   // $sdf_annotate가 찾는 목록

ModPath* Elab::specPort(Scope* c, Symbol* y) {   // 경로 지연의 목적지인 출력 포트인지
  static std::unordered_map<ModuleDecl*, std::unordered_set<Atom>> dst; auto it = dst.find(c->mod);
  if (it == dst.end()) { it = dst.emplace(c->mod, std::unordered_set<Atom>{}).first; for (Item* b : c->mod->items) if (b->k == IK::Specify) for (Item* x : b->items) if (x->k == IK::SpecPath) for (Expr* e : x->list2) { while (!e->a.empty()) e = e->a[0]; if (e->name) it->second.insert(e->name); } }
  if (!it->second.count(y->name) || !y->ty->bits()) return nullptr; ModPath*& m = specPorts[y]; if (!m) { m = new ModPath; m->port = y; } return m;
}
void Elab::bindSpecify(Scope* s, Item* it) {
  for (Item* x : it->items) if (x->k == IK::TimingCheck) try { bindTiming(s, x); } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; }
  static std::unordered_set<Item*> told; if (!opt.specify) return;   // -gspecify가 없으면 Icarus처럼 경로 지연을 쓰지 않는다
  auto once = [&](Item* x, const char* m) { if (told.insert(x).second) warnAt(x->loc, "%s", m); }; vector<PathSrc*>& all = scopePaths[s];
  for (Item* x : it->items) {
    if (x->k == IK::PulseStyle) { if (x->kw == T::kw_showcancelled || x->kw == T::kw_pulsestyle_ondetect) once(x, "pulse style declarations are not supported yet and are ignored"); continue; }
    if (x->k == IK::Var && x->var && x->var->name && x->var->name->rfind("PATHPULSE$", 0) == 0) once(x, "PATHPULSE$ limits are not supported yet and are ignored"); if (x->k != IK::SpecPath) continue;
    try {
      u64 d[12]; size_t nd = std::min<size_t>(x->delay->size(), 12); for (size_t i = 0; i < nd; i++) { BX* b = bindC((*x->delay)[i], s); if (!b->isConst || !(b->ty->bits() || b->ty->isReal())) { err((*x->delay)[i]->loc, "a path delay must be a constant"); throw CompileError{}; } bool neg = b->ty->isReal() ? b->cv.r < 0 : b->ty->sg && b->cv.toI64(true) < 0; d[i] = neg ? 0 : scaleDelay(b->cv, b->ty->sg, s); } fill12(d, nd);
      struct TB { BX* b; Term t; }; auto terms = [&](vector<Expr*>& v, bool src) { vector<TB> o; for (Expr* e : v) { Expr* n = e; while (!n->a.empty()) n = n->a[0]; Symbol* y = n->name ? findIn(s, n->name) : nullptr; if (!y) { err(e->loc, "'%s' is not a port of module '%s'", n->name ? n->name->c_str() : "?", s->mod->name->c_str()); throw CompileError{}; } bool ok = y->isPort && (y->dir == Dir::InOut || y->dir == (src ? Dir::In : Dir::Out)); if (!ok) { err(e->loc, src ? "path source '%s' must be an input or inout port" : "path destination '%s' must be an output or inout port", y->name->c_str()); throw CompileError{}; }
          BX* b = bind(e, s); if (!b->ty->bits()) { err(e->loc, "a path terminal must be a scalar or a vector"); throw CompileError{}; } TB t{b, {}}; t.t.name = y->name; t.t.ty = y->ty; t.t.w = b->ty->w; if (b->op == BO::Sel && b->k.size() == 1) t.t.off = (u32)b->n; else if (b->op != BO::Sig) { err(e->loc, "a path terminal must use constant selects"); throw CompileError{}; } if (t.t.w == 1 && b->op != BO::Sig) { t.t.sel = true; t.t.idx = y->ty->k == Type::PArray ? (y->ty->l > y->ty->r ? y->ty->r + (i64)t.t.off : y->ty->r - (i64)t.t.off) : 0; } o.push_back(t); } return o; };
      auto ss = terms(x->list, true), ds = terms(x->list2, false); bool full = x->genvarDecl;
      if (!full) { bool one = true; for (auto& t : ss) if (t.t.w != 1) one = false; for (auto& t : ds) if (t.t.w != 1) one = false; if ((ss.size() != 1 || ds.size() != 1) && !one) { err(x->loc, "a parallel path (=>) connects one source to one destination (found %zu/%zu)", ss.size(), ds.size()); continue; } if (ss[0].t.w != ds[0].t.w) { err(x->loc, "the source and destination of a parallel path (=>) must have the same width (found %u/%u)", ss[0].t.w, ds[0].t.w); continue; } }
      Ex* cond = nullptr; string key; if (x->cond) { BX* c = bind(x->cond, s); if (c->ty->isReal()) c = toBool(c); if (!c->ty->bits()) { err(x->loc, "a path condition must be a number"); continue; } cond = lower(c); key = condKey(x->cond); }
      for (auto& dt : ds) { Symbol* y = findIn(s, dt.t.name); ModPath* mp = specPort(s, y); if (!mp) { once(x, "path delays are supported only for scalar and vector outputs"); continue; }
        for (auto& st : ss) { u32 n = full ? 1 : dt.t.w; for (u32 i = 0; i < n; i++) {
          auto* p = new PathSrc; p->loc = x->loc; std::copy(d, d + 12, p->d); p->cond = cond; p->key = key; p->ifnone = x->named; p->edge = x->kw == T::kw_posedge ? E_POS : x->kw == T::kw_negedge ? E_NEG : x->kw == T::kw_edge ? E_BOTH : E_ANY; p->s = st.t; p->t = dt.t; p->dl = dt.t.off + i; p->dw = full ? dt.t.w : 1;
          BX* b = st.b; if (n > 1) { b = partSel(b, i, 1, x->loc); auto pick = [&](Term& t) { t.off += i; t.w = 1; t.sel = true; t.idx = t.ty->k == Type::PArray ? (t.ty->l > t.ty->r ? t.ty->r + (i64)t.off : t.ty->r - (i64)t.off) : 0; }; pick(p->s); pick(p->t); } vector<Dep> dp; deps(b, dp); if (dp.size() == 1) p->dep = dp[0]; if (p->edge && p->dep.sig && p->dep.hi > p->dep.lo) p->dep.hi = p->dep.lo;
          mp->src.push_back(p); all.push_back(p); } } }
    } catch (CompileError&) { if (diag.errors >= diag.maxErrors) throw; } }
}
void Elab::finishSpecify() {   // 드라이버를 정한 뒤, 감시를 등록하기 전에 부른다
  finishTiming(); if (specPorts.empty()) return; struct Rg { i64 lsb; u32 w; ModPath* m; }; std::unordered_map<Signal*, vector<Rg>> at;
  for (auto& [y, m] : specPorts) { if (y->k != Symbol::Net) continue; Signal* s = y->sig; i64 l = 0; while (s->alias) { if (s->aPart) l += s->aLsb; s = s->alias; } at[s].push_back({l, y->ty->w, m}); }
  auto attach = [](CaNode* c, CaTarget& t, ModPath* m, u32 lsb) { auto* q = new MpDrv; q->t = t; q->iv = c->isIv && !c->ic; q->mp = m; q->lsb = lsb; MpDrv::B b{}; b.cur = b.out = q->iv ? (u8)0x1d : 3; q->b.assign(t.w, b); t.mp = q; };
  for (CaNode* c : cas) if (c->isInt) { if (c->mp) { for (auto& t : c->t) attach(c, t, c->mp, t.off); continue; } for (auto& t : c->t) { if (!t.l.sig || !t.l.v || t.l.leaf) continue; auto f = at.find(t.l.sig); if (f == at.end()) continue; i64 l = t.l.part ? t.l.lsb : 0; for (auto& r : f->second) if (l >= r.lsb && l + (i64)t.w <= r.lsb + (i64)r.w) { attach(c, t, r.m, (u32)(l - r.lsb)); break; } } }
  for (auto& [s, v] : scopePaths) for (auto* p : v) { if (p->ifnone) for (auto* q : v) if (q->cond && q->s.name == p->s.name && q->t.name == p->t.name && q->dl < p->dl + p->dw && p->dl < q->dl + q->dw) p->rivals.push_back(q); watch(p); }
}

// ---------------------------------------------------------------- SDF
namespace {
struct SdfErr {}; struct SdfEnd {};   // SdfEnd: 괄호를 닫기 전에 파일이 끝났다
struct Sdf {
  int bad = 0, lastInst = 0;   // 처음 구문 오류가 난 줄, 마지막으로 읽은 INSTANCE의 줄
  string txt, file; size_t i = 0; int line = 1; Scope* top; int mtm; char div = '.'; double unit = 1; int unitE = -9; string cellType; vector<Scope*> cells; bool wild = false, incr = false, typeOk = false; std::unordered_set<string> told;   // typeOk: 고른 인스턴스의 모듈이 CELLTYPE과 같다
  struct Port { string name; bool sel = false; i64 idx = 0; u8 edge = 0; bool odd = false, hier = false; }; struct Val { bool ok = false; double v = 0; };
  void say(int l, const char* kind, const string& m) { outStr(1, string("SDF ") + kind + ": " + file + ":" + std::to_string(l) + ": " + m + "\n"); }
  void info(int l, const string& m) { if (opt.sdfInfo) say(l, "INFO", m); }
  void once(int l, const string& m) { if (opt.sdfWarn) say(l, "WARNING", m); else if (told.insert(m).second && !diag.noWarn) fprintf(stderr, "SDF WARNING: %s:%d: %s\n", file.c_str(), l, m.c_str()); }   // 지원하지 않는 항목은 컴파일 경고처럼 stderr에 낸다
  void ws() {
    for (; i < txt.size(); i++) { char c = txt[i]; if (c == '\n') line++; else if (c == '/' && i + 1 < txt.size() && txt[i + 1] == '/') { while (i < txt.size() && txt[i] != '\n') i++; i--; } else if (c == '/' && i + 1 < txt.size() && txt[i + 1] == '*') { i += 2; while (i + 1 < txt.size() && !(txt[i] == '*' && txt[i + 1] == '/')) { if (txt[i] == '\n') line++; i++; } i++; } else if (!isspace((u8)c)) break; } }
  char peek() { ws(); return i < txt.size() ? txt[i] : 0; } bool is(char c) { if (peek() != c) return false; i++; return true; } void need(char c) { if (!is(c)) throw SdfErr{}; }
  static bool idc(char c) { return isalnum((u8)c) || c == '_' || c == '$'; }
  void syntax() { if (!bad) bad = line; say(line, "ERROR", "syntax error"); }
  template <class F> bool guard(int l, const string& m, F f) { size_t a = i; int la = line; try { f(); return true; } catch (SdfErr&) { syntax(); say(l, "ERROR", m); i = a; line = la; rest(); return false; } }   // 여는 괄호 뒤에서 부른다. f가 닫는 괄호까지 읽다가 구문 오류를 내면, 알리고 그 괄호의 끝부터 계속한다
  string word() { ws(); string r; while (i < txt.size()) { if (txt[i] == '\\' && i + 1 < txt.size()) { r += txt[i + 1]; i += 2; } else if (idc(txt[i])) r += txt[i++]; else break; } if (r.empty()) throw SdfErr{}; return r; }
  string kw() { string r = word(); for (char& c : r) c = (char)toupper(c); return r; } bool ahead(const char* k) { size_t a = i; int l = line; bool ok = false; try { ok = is('(') && kw() == k; } catch (SdfErr&) {} i = a; line = l; return ok; }
  string str() { need('"'); string r; while (i < txt.size() && txt[i] != '"') { if (txt[i] == '\n') line++; r += txt[i++]; } if (i >= txt.size()) throw SdfEnd{}; i++; return r; }
  void rest() { for (int d = 1; d;) { char c = peek(); if (!c) throw SdfEnd{}; if (c == '"') { str(); continue; } i++; if (c == '\\') i++; else if (c == '(') d++; else if (c == ')') d--; } }   // 닫는 괄호까지 건너뛴다
  bool num(double& v) { ws(); size_t a = i; if (txt[a] == '+' || txt[a] == '-') a++; if (a >= txt.size() || !(isdigit((u8)txt[a]) || txt[a] == '.')) return false; const char* s = txt.c_str() + i; char* e; v = strtod(s, &e); i += (size_t)(e - s); return true; }
  vector<string> path() { vector<string> r{word()}; for (;;) { if (i < txt.size() && txt[i] == '[') { size_t e = txt.find(']', i); if (e == string::npos || e + 1 >= txt.size() || txt[e + 1] != div) return r; r.back() += txt.substr(i, e + 1 - i); i = e + 1; } if (i < txt.size() && txt[i] == div) { i++; r.push_back(word()); } else return r; } }
  Port port() { Port p; for (auto& x : path()) { p.hier = !p.name.empty(); p.name += (p.hier ? "." : "") + x; } if (is('[')) { double v; if (!num(v)) throw SdfErr{}; p.sel = true; p.idx = (i64)v; if (is(':')) { if (!num(v)) throw SdfErr{}; p.odd = true; } need(']'); } return p; }
  Port portSpec() {   // 에지가 붙은 포트. odd: 아직 지원하지 않는 모양
    if (!is('(')) return port(); ws(); string e; if (isdigit((u8)txt[i])) { e = txt.substr(i, 2); i += 2; } else e = kw(); if (e == "COND") { rest(); Port p; p.odd = true; return p; } for (char& c : e) c = (char)toupper(c); Port p = port(); need(')'); p.edge = e == "POSEDGE" || e == "01" ? E_POS : e == "NEGEDGE" || e == "10" ? E_NEG : E_BOTH; return p; }
  Val triple() { Val v[3]; int n = 0; for (;; n++) { if (n > 2) throw SdfErr{}; v[n].ok = num(v[n].v); if (!is(':')) break; } return n ? v[mtm] : v[0]; }
  Val rvalue() { need('('); if (peek() == '(') { Val v = rvalue(); while (peek() == '(') rvalue(); need(')'); say(line, "WARNING", "Pulse rejection limits ignored"); return v; } Val v = triple(); need(')'); return v; }

  // 대상 찾기
  static bool isInst(Scope* s) { return s->k == Scope::Module || s->k == Scope::Interface || s->k == Scope::Program; }
  static void walk(Scope* s, const std::function<void(Scope*)>& f) { if (isInst(s)) f(s); for (Scope* c : s->kids) if (isInst(c) || c->k == Scope::GenBlk) walk(c, f); }
  void select() {   // 고르지 못하면 cells가 비고, 그 CELL의 항목은 읽기만 한다
    cells.clear(); wild = typeOk = false; peek(); int l = line; need('('); if (kw() != "INSTANCE") throw SdfErr{}; vector<string> p; string full;   // full: 이스케이프를 풀지 않은 이름
    if (!guard(l, "Invalid/malformed INSTANCE argument", [&] { if (is('*')) wild = true; else if (peek() != ')') { size_t b = i; p = path(); while (i < txt.size() && txt[i] == '[') { size_t e = txt.find(']', i); if (e == string::npos) throw SdfErr{}; p.back() += txt.substr(i, e + 1 - i); i = e + 1; } full = txt.substr(b, i - b); } need(')'); })) { wild = false; return; }
    lastInst = l; typeOk = true; if (div != '.') for (size_t k = 0; k < full.size(); k++) { if (full[k] == '\\') k++; else if (full[k] == div) full[k] = '.'; }
    if (wild) { Atom n = intern(cellType); walk(top, [&](Scope* s) { if (s->mod->name == n) cells.push_back(s); }); if (cells.empty()) once(l, "No instance of " + cellType + " in " + hierName(top) + "."); return; }
    Scope* s = top; if (!p.empty()) {
      for (auto& x : p) { Scope* n = nullptr; for (Scope* c : s->kids) if ((isInst(c) || c->k == Scope::GenBlk) && c->name && *c->name == x) n = c; if (!n) { say(l, "ERROR", "Cannot find " + x + " in scope " + hierName(s) + "."); say(l, "ERROR", "Unable to find " + full + " in scope " + hierName(top) + "."); return; } s = n; }
      typeOk = isInst(s) && *s->mod->name == cellType; if (!isInst(s)) say(l, "ERROR", "Scope " + p.back() + " in " + hierName(s) + " is not a module."); else if (!typeOk) say(l, "ERROR", "Module " + p.back() + " in " + hierName(s) + " is not a " + cellType + "; it is a " + *s->mod->name); }
    cells.push_back(s); }
  static vector<PathSrc*> explode(Scope* c, PathSrc* p) {   // 벡터 경로를 비트별 경로로 나눈다
    auto& all = scopePaths[c]; vector<PathSrc*> r; ModPath* m = gElab->specPorts[gElab->findIn(c, p->t.name)]; auto pick = [](Term& t, u32 i) { t.off += i; t.w = 1; t.sel = true; t.idx = t.ty->k == Type::PArray ? (t.ty->l > t.ty->r ? t.ty->r + (i64)t.off : t.ty->r - (i64)t.off) : 0; };
    for (u32 a = 0; a < p->s.w; a++) for (u32 b = 0; b < p->dw; b++) { auto* q = new PathSrc(*p); pick(q->s, a); pick(q->t, b); q->dl += b; q->dw = 1; if (q->dep.sig) { q->dep.lo += (i32)a; q->dep.hi = q->dep.lo; watch(q); } r.push_back(q); m->src.push_back(q); all.push_back(q); }
    if (p->dep.sig) delSens(p->dep.sig, p); std::erase(m->src, p); std::erase(all, p); for (auto* o : all) if (std::erase(o->rivals, p)) o->rivals.insert(o->rivals.end(), r.begin(), r.end()); return r; }
  static string show(const Port& p) { return p.name + (p.sel ? "[" + std::to_string(p.idx) + "]" : ""); } static const char* edgeStr(u8 e) { return e == E_POS ? "posedge " : e == E_NEG ? "negedge " : e ? "edge " : ""; }
  void iopath(int l, const string* key, bool ifnone) {
    Port s = portSpec(), t = port(); vector<Val> v; while (peek() == '(') { if (ahead("RETAIN")) { need('('); kw(); rest(); once(l, "RETAIN is not supported and is ignored."); continue; } v.push_back(rvalue()); } need(')'); size_t n = v.size(); if (n != 1 && n != 2 && n != 3 && n != 6 && n != 12) { say(l, "ERROR", "Invalid/malformed IOPATH"); return; }
    if (s.odd || t.odd) { once(l, "part selects and conditions on IOPATH ports are not supported; the entry is ignored."); return; }
    for (Scope* c : cells) { bool hit = false; auto same = [](const Port& a, const Term& b) { return b.name && !a.hier && a.name == *b.name; }; auto range = [](const Port& a, const Term& b, u32 w) { if (!a.sel || b.sel) return !a.sel || a.idx == b.idx; i64 o = b.ty->k == Type::PArray ? (b.ty->l > b.ty->r ? a.idx - b.ty->r : b.ty->r - a.idx) : a.idx; return o >= b.off && o < (i64)b.off + w; };
      auto ok = [&](PathSrc* p) { return same(s, p->s) && same(t, p->t) && range(s, p->s, p->s.w) && range(t, p->t, p->dw) && (!s.edge || s.edge == p->edge) && (!ifnone || p->ifnone) && (!key || p->key == *key); };
      vector<PathSrc*> list = scopePaths[c]; if (s.sel || t.sel) { for (auto* p : list) if (ok(p) && ((s.sel && !p->s.sel && p->s.w > 1) || (t.sel && !p->t.sel && p->dw > 1))) explode(c, p); list = scopePaths[c]; }
      for (auto* p : list) if (ok(p)) { hit = true; bool any = false; u64 d[12]; std::copy(p->d, p->d + 12, d); for (size_t k = 0; k < n; k++) if (v[k].ok) { any = true; double x = sdfScale(v[k].v * unit, unitE, c); u64 tk = scaleDelay(Value::mkReal(std::fabs(x)), true, c); d[k] = !incr ? (x < 0 ? 0 : tk) : x < 0 ? (d[k] > tk ? d[k] - tk : 0) : d[k] + tk; } if (any) { fill12(d, n); std::copy(d, d + 12, p->d); } }
      if (!hit) say(l, "ERROR", string("Unable to match ") + (ifnone ? "CONDELSE " : "") + "ModPath " + edgeStr(s.edge) + show(s) + " -> " + show(t) + " in " + hierName(c)); } }
  struct Pin { vector<string> path; bool sel = false; i64 idx = 0; string base() const { string r; for (auto& x : path) r += (r.empty() ? "" : ".") + x; return r; } string name() const { return base() + (sel ? "[" + std::to_string(idx) + "]" : ""); } };   // 계층 이름으로 적은 포트
  Pin pin() { Pin p; p.path = path(); if (is('[')) { double v; if (!num(v)) throw SdfErr{}; p.sel = true; p.idx = (i64)v; need(']'); } return p; }
  void interconnect(int l, bool lone) {   // (INTERCONNECT source load 지연), (PORT load 지연): load 포트의 버퍼에 지연을 준다(32.4.4). 지연은 load 포트가 있는 모듈의 시간 단위로 바꾼다
    const char* kw = lone ? "PORT" : "INTERCONNECT"; Pin a; if (!lone) a = pin(); Pin b = pin(); vector<Val> v; while (peek() == '(') v.push_back(rvalue()); need(')'); size_t n = v.size();
    if (n != 1 && n != 2 && n != 3 && n != 6 && n != 12) { say(l, "ERROR", string("Invalid/malformed ") + kw); return; }
    if (!opt.interconnect) { once(l, string(kw) + " delays are used only with -ginterconnect; the entry is ignored."); return; }
    for (Scope* c : cells) {
      auto find = [&](const Pin& p, Scope*& s, bool tell) -> Symbol* { s = c; for (size_t k = 0; k + 1 < p.path.size(); k++) { Scope* nx = nullptr; for (Scope* q : s->kids) if ((isInst(q) || q->k == Scope::GenBlk) && q->name && *q->name == p.path[k]) nx = q; if (!nx) { if (tell) say(l, "ERROR", "Submodule " + p.path[k] + " in port path not found!"); return nullptr; } s = nx; } if (!isInst(s)) return nullptr; for (auto& pi : s->ports) if (pi.sym && pi.name && *pi.name == p.path.back()) return pi.sym; return nullptr; };
      auto bits = [](Symbol* y, const Pin& p, u32& lo, u32& cnt) { const Type* t = y->ty; if (!t || !t->bits()) return false; if (!p.sel) { lo = 0; cnt = t->w; return true; } if (t->k != Type::PArray) return false; i64 o = t->l > t->r ? p.idx - t->r : t->r - p.idx; u32 ew = t->el ? t->el->w : 1; if (o < 0 || (u64)(o + 1) * ew > t->w) return false; lo = (u32)o * ew; cnt = ew; return true; };
      Scope *ss = nullptr, *ls = nullptr; Symbol* sy = lone ? nullptr : find(a, ss, false); Symbol* ly = find(b, ls, true); u32 slo = 0, sn = 0, llo = 0, ln = 0;
      if (!ly) { say(l, "ERROR", lone ? "Could not find port " + b.name() + "!" : "Could not find handles for both ports!"); continue; }
      if (!bits(ly, b, llo, ln)) { say(l, "ERROR", string(kw) + " port " + b.base() + " has no bit [" + std::to_string(b.idx) + "]."); continue; } if (sy && !bits(sy, a, slo, sn)) sy = nullptr;
      IcDrv* d = icPort(ly); vector<vector<std::pair<IcDrv*, u32>>> to(ln); bool ok = true;   // load 비트마다 지연을 줄 버퍼. 바깥 net과 합친 output이면 그 net을 받는 위쪽 포트와 연결된 포트들이다(32.4.4)
      for (u32 j = 0; j < ln && ok; j++) { if (d) to[j].push_back({d, llo + j}); else if (ly->dir == Dir::Out) to[j] = icFed(ly, llo + j); ok = !to[j].empty(); }
      if (!ok) { say(l, "ERROR", "Could not find intermodpath!"); string m = "port " + hierName(ls) + "." + b.path.back() + " cannot take an interconnect delay (an inout or unconnected port, a variable, the destination of a specify path, or a connection of another width or type)"; if (told.insert(m).second && !diag.noWarn) fprintf(stderr, "SDF WARNING: %s:%d: %s\n", file.c_str(), l, m.c_str()); continue; }
      // source가 없거나 load와 다른 net이면 경고하고 그래도 load에 준다(32.4.4)
      bool conn = sy != nullptr; for (u32 j = 0; conn && j < ln; j++) { bool hit = false; auto [dj, bj] = to[j][0]; if (sn == ln) hit = icSameNet(sy, slo + j, dj, bj); else for (u32 k = 0; k < sn && !hit; k++) hit = icSameNet(sy, slo + k, dj, bj); conn = hit; }
      if (!lone && !conn) once(l, "INTERCONNECT source " + a.name() + (sy ? " is not on the net of load " : " is not found; load ") + b.name() + (sy ? "; the delay is used for all sources of the load." : " uses the delay for all its sources."));
      for (u32 j = 0; j < ln; j++) for (auto [dj, bj] : to[j]) { auto& q = dj->b[bj]; u64 t[12] = {0}; if (q.d) std::copy(q.d, q.d + 12, t); bool any = false;
        for (size_t k = 0; k < n; k++) if (v[k].ok) { any = true; double x = sdfScale(v[k].v * unit, unitE, ls); u64 tk = scaleDelay(Value::mkReal(std::fabs(x)), true, ls); t[k] = !incr ? (x < 0 ? 0 : tk) : x < 0 ? (t[k] > tk ? t[k] - tk : 0) : t[k] + tk; }
        if (!any) continue; fill12(t, n); if (!q.d) q.d = new u64[12]; std::copy(t, t + 12, q.d); Symbol* from = conn ? sy : nullptr; u32 fb = conn ? slo + (sn == ln ? j : 0) : 0;
        if (q.set && from && q.from && (q.from != from || q.fromBit != fb)) once(l, "INTERCONNECT delays from different sources to one load are not kept apart; the last delay is used for all sources of " + b.name() + "."); q.set = true; q.from = from; q.fromBit = fb; } } }
  string condText() {   // (IOPATH 앞까지의 조건식을 Verilog 식으로 읽어 비교용 글로 바꾼다
    if (peek() == '"') str(); peek(); size_t a = i; for (int d = 0; d || !ahead("IOPATH");) { char c = peek(); if (!c || (c == ')' && !d)) throw SdfErr{}; d += (c == '(') - (c == ')'); i += c == '\\' ? 2 : 1; } return keyOf(a, i); }
  string keyOf(size_t a, size_t end) {   // 이름에 계층이 있으면 "?"(어느 조건과도 같지 않다). 모델의 조건에는 그 모듈의 신호만 쓸 수 있다(30.4.4.1, 31.7)
    string v; auto id0 = [&](size_t k) { return k < end && (isalpha((u8)txt[k]) || txt[k] == '_' || txt[k] == '\\'); };
    for (size_t k = a; k < end;) { if (id0(k)) { v += '\\'; for (; k < end && (idc(txt[k]) || txt[k] == '\\'); k++) { if (txt[k] == '\\') k++; v += txt[k]; } v += ' '; if (k < end && txt[k] == div && id0(k + 1)) return "?"; } else if (isdigit((u8)txt[k]) || txt[k] == '\'') { while (k < end && (isalnum((u8)txt[k]) || txt[k] == '\'' || txt[k] == '_')) v += txt[k++]; } else { if (txt[k] == ']' && k + 1 < end && txt[k + 1] == div && id0(k + 2)) return "?"; v += txt[k++]; } }
    PreOut po; po.text = v + "\n"; po.segs.push_back({0, 0, 1, false}); struct Quiet { Diag d = diag; Quiet() { diag.mute = true; diag.errors = 0; } ~Quiet() { diag = d; } } quiet;   // 여기서 난 오류는 SDF의 구문 오류로 알린다
    try { ParseResult r{}; Parser p(lex(po), r); Expr* e = p.expr(); if (!p.is(T::Eof) || diag.errors) throw SdfErr{}; return condKey(e); } catch (CompileError&) { throw SdfErr{}; } }
  void delDef() {
    int l = line; need('('); string k = kw(); guard(l, "Invalid/malformed " + k, [&] {
      if (k == "IOPATH") { iopath(l, nullptr, false); return; } if (k == "CONDELSE") { need('('); if (kw() != "IOPATH") throw SdfErr{}; iopath(l, nullptr, true); need(')'); return; }
      if (k == "COND") { string key = condText(); if (key == "?") { need('('); kw(); rest(); need(')'); once(l, "COND not supported."); return; } need('('); kw(); iopath(l, &key, false); need(')'); return; }
      if (k == "INTERCONNECT" || k == "PORT") { interconnect(l, k == "PORT"); return; }
      once(l, k + " is not supported and is ignored."); rest(); }); }
  void toLast() {   // 지금 괄호 안의 마지막 항목(포트)으로 간다. COND의 조건과 포트 사이에는 구분자가 없다
    size_t b = 0; int bl = 0; auto step = [&] { if (txt[i] == '\\') i += 2; else if (txt[i] == '[') { size_t e = txt.find(']', i); if (e == string::npos) throw SdfErr{}; i = e + 1; } else i++; };
    for (;;) { char c = peek(); if (!c) throw SdfErr{}; if (c == ')') break; bool id = idc(c) || c == '\\'; if (id || c == '(') { b = i; bl = line; } if (c == '(') { i++; rest(); } else if (id) while (i < txt.size() && (idc(txt[i]) || strchr("\\'[", txt[i]) || txt[i] == div)) step(); else i++; }
    if (!b) throw SdfErr{}; i = b; line = bl; }
  SdfEv event() {   // 타이밍 체크의 사건: 포트, (에지 포트), (COND 조건 포트), (COND 조건 (에지 포트))
    SdfEv e; bool cond = ahead("COND"); if (cond) { need('('); kw(); if (peek() == '"') str(); ws(); size_t a = i; toLast(); e.cond = keyOf(a, i); if (e.cond.rfind("<!>", 0) == 0) e.cond[1] = '~'; }   // 한 비트의 !와 ~는 같다. 체크의 조건에는 ~만 쓸 수 있다(31.7)
    bool ed = is('('); if (ed) { ws(); string w; if (i < txt.size() && isdigit((u8)txt[i])) { w = txt.substr(i, 2); i += 2; for (char& c : w) c = (char)toupper(c); } else w = kw(); if (!(e.edge = sdfEdge(w))) throw SdfErr{}; }
    int l = line; Port p = port(); if (ed) need(')'); if (cond) need(')'); e.name = p.name; e.sel = p.sel; e.idx = p.idx; if (p.odd || p.hier) { once(l, "part selects and hierarchical names in timing checks are not supported; the entry is ignored."); e.name.clear(); } return e; }
  static string show(const SdfEv& e) { return e.name + (e.sel ? "[" + std::to_string(e.idx) + "]" : ""); }
  void check() {
    static const std::map<string, std::pair<int, int>> K = {{"SETUP", {2, 1}}, {"HOLD", {2, 1}}, {"SETUPHOLD", {2, 2}}, {"RECOVERY", {2, 1}}, {"REMOVAL", {2, 1}}, {"RECREM", {2, 2}}, {"SKEW", {2, 1}}, {"TIMESKEW", {2, 1}}, {"FULLSKEW", {2, 2}}, {"BIDIRECTSKEW", {2, 2}}, {"WIDTH", {1, 1}}, {"PERIOD", {1, 1}}, {"NOCHANGE", {2, 2}}};   // 사건과 값의 수
    SdfTchk c; int l = c.line = line; need('('); c.kw = kw(); auto k = K.find(c.kw); if (k == K.end()) { once(l, c.kw + " is not supported and is ignored."); rest(); return; } bool two = k->second.first == 2; SdfEv e[2];
    if (!guard(l, "Syntax error in TIMINGCHECK SPEC", [&] {
      e[0] = event(); if (two) e[1] = event(); for (int n = 0; n < k->second.second; n++) { Val v = rvalue(); c.has[n] = v.ok; c.v[n] = v.v * unit; } c.exp = unitE;
      while (peek() == '(') { i++; string w = kw(); if (w != "SCOND" && w != "CCOND") throw SdfErr{}; if (peek() == '"') str(); size_t b = i; rest(); (w == "SCOND" ? c.stamp : c.check) = keyOf(b, i - 1); } need(')'); })) return;
    if (e[0].name.empty() || (two && e[1].name.empty()) || !typeOk || (!c.has[0] && !c.has[1])) return; bool df = c.kw == "SETUP" || c.kw == "HOLD" || c.kw == "SETUPHOLD"; c.ref = e[df]; c.data = e[!df];   // 이 셋은 데이터를 먼저 적는다
    for (Scope* s : cells) if (!sdfTiming(s, c, [this](int n, const char* kd, const string& m) { say(n, kd, m); }, opt.sdfInfo)) say(l, "ERROR", "Unable to match " + c.kw + " " + (two ? show(e[0]) + " -> " + show(e[1]) : string(e[0].edge == sdfEdge("POSEDGE") ? "posedge " : e[0].edge == sdfEdge("NEGEDGE") ? "negedge " : "") + show(e[0])) + " in " + hierName(s)); }
  void cell() {
    need('('); if (kw() != "CELLTYPE") throw SdfErr{}; cellType = str(); need(')'); select();
    while (!is(')')) { int l = line; need('('); string k = kw(); if (k != "DELAY" && k != "TIMINGCHECK") { once(l, k + " is not supported and is ignored."); rest(); continue; }
      guard(l, k == "DELAY" ? "Syntax error in CELL DELAY SPEC" : "Syntax error in TIMINGCHECK SPEC", [&] { while (!is(')')) { if (k != "DELAY") { check(); continue; } int l2 = line; need('('); string d = kw(); if (d != "ABSOLUTE" && d != "INCREMENT") { once(l2, d + " is not supported and is ignored."); rest(); continue; } incr = d == "INCREMENT"; while (!is(')')) delDef(); } }); } }
  void parse() {
    bool stop = false; try { need('('); if (kw() != "DELAYFILE") throw SdfErr{};
      while (!is(')')) { int l = line; need('('); string k = kw(); if (k == "CELL") { guard(l, "Syntax error in CELL", [&] { cell(); }); continue; } guard(l, "Invalid/malformed " + k, [&] {
        if (k == "DIVIDER") { char c = peek(); if (c == '.' || c == '/') { div = c; info(l, string("Divider: \"") + c + "\""); } else say(l, "ERROR", "Invalid DIVIDER"); }
        else if (k == "SDFVERSION" || k == "DESIGN" || k == "DATE" || k == "VENDOR" || k == "PROGRAM" || k == "VERSION" || k == "PROCESS") { if (peek() == '"') { string v = str(); info(l, string(k == "SDFVERSION" ? "Version" : k == "DESIGN" ? "Design" : k == "DATE" ? "Date" : k == "VENDOR" ? "Vendor" : k == "PROGRAM" ? "Program" : k == "VERSION" ? "Program Version" : "Process") + ": " + v); } }
        else if (k == "VOLTAGE" || k == "TEMPERATURE") { if (peek() != ')') { Val v = triple(); if (!v.ok) say(l, "ERROR", "Chosen value not defined."); else info(l, strf("%s: %f", k == "VOLTAGE" ? "Voltage" : "Temperature", v.v)); } }
        else if (k == "TIMESCALE") { double v = 1; ws(); size_t a = i; num(v); bool re = txt.substr(a, i - a).find('.') != string::npos; string u = word(); info(l, re ? strf("Timescale: %f%s", v, u.c_str()) : strf("Timescale: %lu%s", (unsigned long)v, u.c_str())); static const std::map<string, int> U = {{"s", 0}, {"ms", -3}, {"us", -6}, {"ns", -9}, {"ps", -12}, {"fs", -15}}; auto f = U.find(u); if (f == U.end()) say(l, "ERROR", "Unknown TIMESCALE unit \"" + u + "\"; using 1ns."); else { unit = v; unitE = f->second; } }
        rest(); }); }
    } catch (SdfErr&) { stop = true; syntax(); say(line, "ERROR", "Invalid DELAYFILE format"); } catch (SdfEnd&) { stop = true; syntax(); }
    if (bad) outStr(1, "SDF ERROR: " + file + (stop ? ": SDF parsing stopped" : ": SDF parsed with syntax errors") + ". Earlier annotation updates remain in effect. First parser error at line " + std::to_string(bad) + "." + (lastInst ? " Last INSTANCE processed at line " + std::to_string(lastInst) + "." : "") + "\n"); }
};
}  // namespace
void Elab::sdfAnnotate(CodeGen& g, Expr* e) {
  vector<Expr*> a = e->a; SrcLoc l = e->loc; Scope* s = g.sc->modScope(); if (a.empty() || !a[0] || a.size() > 7) { err(l, "$sdf_annotate: wrong number of arguments"); throw CompileError{}; }
  if (!opt.specify) { warnAt(l, "$sdf_annotate is ignored because specify blocks are not used (add -gspecify)"); return; }
  BX* f = bind(a[0], g.sc); if (!f->ty->bits() && f->ty->k != Type::Str) { err(l, "$sdf_annotate: the file name must be a string"); throw CompileError{}; } Ex* fn = lower(conv(f, tyString, l)); if (a.size() > 1 && a[1]) { BX* b = nameRef(a[1], g.sc); if (b->op != BO::ScopeR || !b->sc) { err(l, "$sdf_annotate: the second argument must be a module instance"); throw CompileError{}; } s = b->sc; }
  Ex* m = a.size() > 4 && a[4] ? lower(conv(bind(a[4], g.sc), tyString, l)) : nullptr; for (size_t i : {2, 3, 5, 6}) if (a.size() > i && a[i]) { warnAt(l, "$sdf_annotate: only the file, instance and mtm_spec arguments are used"); break; }
  auto* t = new FnTask; t->loc = l; t->sc = g.sc; t->fn = [=](Frame* fr, Thread*) {
    Value v; Sdf d; d.file = fn->evp(fr, v)->str(); std::ifstream in(d.file); if (!in) { rtWarn(l, "Unable to open SDF file \"%s\". Skipping this annotation.", d.file.c_str()); return 0; } std::stringstream ss; ss << in.rdbuf(); d.txt = ss.str(); d.top = s; d.mtm = opt.mtm; if (opt.sdfInfo) outStr(1, "SDF INFO: Loading " + d.file + " from " + locStr(l) + "\n");
    if (m) { Value w; string q = m->evp(fr, w)->str(); if (q == "MINIMUM") d.mtm = 0; else if (q == "TYPICAL") d.mtm = 1; else if (q == "MAXIMUM") d.mtm = 2; else if (!q.empty() && q != "TOOL_CONTROL") rtWarn(l, "$sdf_annotate: unknown mtm_spec \"%s\"", q.c_str()); } d.parse(); sdfTimingDone([&](int n, const char* kd, const string& m) { d.say(n, kd, m); }); return 0; }; emit(g, Op::Sys, l).p = t;
}
