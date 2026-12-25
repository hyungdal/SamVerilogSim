// CDCL SAT 풀이기: 두 리터럴 감시, 첫 UIP 학습, 활동도 순서, 재시작, 가정(assumption).
// 제약 풀이기(cons.cpp)가 비트 단위로 편 제약을 푼다. 절은 지우지 않는다(문제가 작다).
// 절로 이어지지 않은 변수 묶음은 서로 영향을 주지 않으므로 solve는 한 묶음만 푼다. 다른 묶음의 답은 그대로 둔다.
#include "sat.h"

void Sat::reset(u64 seed) {
  for (size_t i = 0; i < 2 * as.size(); i++) watch[i].clear();
  as.clear(); phase.clear(); seen.clear(); model.clear(); dec.clear(); neg.clear(); pri.clear(); lvl.clear(); why.clear(); uf.clear(); act.clear(); hpos.clear(); mem.clear(); trail.clear(); lim.clear(); heap.clear();
  qh = 0; inc = 1; ok = true; conflicts = 0; limit = 400000; rs = seed | 1; newVar(false); as[0] = 1;   // 변수 0 = 참
}
u32 Sat::rnd() { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (u32)(rs >> 16); }

int Sat::newVar(bool decide) {
  int x = (int)as.size(); as.push_back(0); phase.push_back(rnd() & 1); seen.push_back(0); model.push_back(0); dec.push_back(decide); neg.push_back(0); pri.push_back(0); lvl.push_back(0); why.push_back(-1); uf.push_back(x);
  act.push_back((rnd() & 0xffff) * 1e-9); hpos.push_back(-1); if (watch.size() < 2 * as.size()) watch.resize(2 * as.size()); return 2 * x;
}
void Sat::shuffle(const vector<int>& scope, bool zero) { for (int x : scope) { phase[(size_t)x] = zero ? neg[(size_t)x] : rnd() & 1; act[(size_t)x] = pri[(size_t)x] + (rnd() & 0xffff) * 1e-9; } inc = 1; }
int Sat::root(int x) { while (uf[(size_t)x] != x) { uf[(size_t)x] = uf[(size_t)uf[(size_t)x]]; x = uf[(size_t)x]; } return x; }
void Sat::link(int a, int b) { a = root(a >> 1); b = root(b >> 1); if (a != b) uf[(size_t)a] = b; }
int Sat::group(int lit) { return root(lit >> 1); }
// 변수를 굳히면 그 변수를 거쳐서만 이어지던 부분들이 갈라진다(a[i] >= a[i-1]의 사슬). 남은 절로 묶음을 다시 만든다.
// 아직 참이 아닌 절은 감시하는 두 리터럴이 모두 정해지지 않은 변수이므로(단위 절의 전파가 끝난 뒤다) scope 변수의 감시 목록만 보면 다 나온다. 배운 절도 잇는 것으로 본다
void Sat::split(const vector<int>& scope) {
  for (int x : scope) uf[(size_t)x] = x;
  for (int x : scope) for (int l = 2 * x; l <= 2 * x + 1; l++) for (int ci : watch[(size_t)l]) {
    const int* c = &mem[(size_t)ci + 1]; int n = mem[(size_t)ci], f = -1; bool sat = c[0] != l;   // 절은 감시 목록 두 곳에 있다. 한 번만 본다
    for (int k = 0; k < n && !sat; k++) sat = v(c[k]) > 0;
    if (sat) continue;
    for (int k = 0; k < n; k++) if (!v(c[k])) { if (f < 0) f = c[k]; else link(f, c[k]); } }
}

// ---- 활동도 순서 힙(큰 것이 위). 결정 변수만 들어간다
void Sat::up(int i) { int x = heap[(size_t)i]; while (i > 0) { int p = (i - 1) / 2; if (act[(size_t)heap[(size_t)p]] >= act[(size_t)x]) break; heap[(size_t)i] = heap[(size_t)p]; hpos[(size_t)heap[(size_t)i]] = i; i = p; } heap[(size_t)i] = x; hpos[(size_t)x] = i; }
void Sat::down(int i) {
  int x = heap[(size_t)i], n = (int)heap.size();
  for (;;) { int c = 2 * i + 1; if (c >= n) break; if (c + 1 < n && act[(size_t)heap[(size_t)c + 1]] > act[(size_t)heap[(size_t)c]]) c++; if (act[(size_t)heap[(size_t)c]] <= act[(size_t)x]) break; heap[(size_t)i] = heap[(size_t)c]; hpos[(size_t)heap[(size_t)i]] = i; i = c; }
  heap[(size_t)i] = x; hpos[(size_t)x] = i;
}
void Sat::push(int x) { if (hpos[(size_t)x] >= 0 || !dec[(size_t)x]) return; hpos[(size_t)x] = (int)heap.size(); heap.push_back(x); up(hpos[(size_t)x]); }
void Sat::bump(int x) {
  if ((act[(size_t)x] += inc) > 1e100) { for (double& a : act) a *= 1e-100; inc *= 1e-100; }
  if (hpos[(size_t)x] >= 0) up(hpos[(size_t)x]);
}
int Sat::pick() {
  while (!heap.empty()) {
    int x = heap[0]; heap[0] = heap.back(); hpos[(size_t)heap[0]] = 0; heap.pop_back(); hpos[(size_t)x] = -1; if (!heap.empty()) down(0);
    if (!as[(size_t)x]) return 2 * x + (phase[(size_t)x] ? 0 : 1); }
  return -1;
}

// ---- 절
int Sat::attach(const vector<int>& c) { int ci = (int)mem.size(); mem.push_back((int)c.size()); mem.insert(mem.end(), c.begin(), c.end()); watch[(size_t)c[0]].push_back(ci); watch[(size_t)c[1]].push_back(ci); return ci; }
void Sat::add(std::initializer_list<int> c) { tmp.assign(c); addClause(tmp); }
void Sat::addClause(vector<int>& c) {
  if (!ok) return; std::sort(c.begin(), c.end()); size_t n = 0;
  for (size_t i = 0; i < c.size(); i++) {
    int l = c[i]; if (v(l) > 0 || (n && c[n - 1] == (l ^ 1))) return;   // 이미 참이거나 x와 ~x가 함께 있다
    if (v(l) < 0 || (n && c[n - 1] == l)) continue; c[n++] = l; }
  c.resize(n);
  if (c.empty()) { ok = false; return; }
  if (c.size() == 1) { enqueue(c[0], -1); if (propagate() >= 0) ok = false; return; }
  for (size_t i = 1; i < c.size(); i++) link(c[0], c[i]);
  attach(c);
}
void Sat::enqueue(int l, int reason) { size_t x = (size_t)l >> 1; as[x] = l & 1 ? -1 : 1; lvl[x] = level(); why[x] = reason; trail.push_back(l); }
void Sat::cancel(int level) {
  if (this->level() <= level) return;
  for (size_t i = trail.size(); i-- > (size_t)lim[(size_t)level];) { size_t x = (size_t)trail[i] >> 1; phase[x] = as[x] > 0; as[x] = 0; push((int)x); }
  trail.resize((size_t)lim[(size_t)level]); lim.resize((size_t)level); qh = trail.size();
}
int Sat::propagate() {   // 충돌한 절의 자리, 없으면 -1
  while (qh < trail.size()) {
    int np = trail[qh++] ^ 1; auto& ws = watch[(size_t)np]; size_t j = 0;
    for (size_t i = 0; i < ws.size(); i++) {
      int ci = ws[i]; int* c = &mem[(size_t)ci + 1]; int n = mem[(size_t)ci]; if (c[0] == np) std::swap(c[0], c[1]);
      if (v(c[0]) > 0) { ws[j++] = ci; continue; }
      bool moved = false; for (int k = 2; k < n; k++) if (v(c[k]) >= 0) { std::swap(c[1], c[k]); watch[(size_t)c[1]].push_back(ci); moved = true; break; }
      if (moved) continue;
      ws[j++] = ci;
      if (v(c[0]) < 0) { for (i++; i < ws.size(); i++) ws[j++] = ws[i]; ws.resize(j); qh = trail.size(); return ci; }
      enqueue(c[0], ci); }
    ws.resize(j); }
  return -1;
}
void Sat::analyze(int confl, vector<int>& out, int& bt) {   // 첫 UIP까지 거슬러 올라가 배운 절을 만든다
  out.assign(1, 0); int pathC = 0, p = -1; size_t idx = trail.size();
  do {
    const int* c = &mem[(size_t)confl + 1]; int n = mem[(size_t)confl];
    for (int k = p == -1 ? 0 : 1; k < n; k++) { int q = c[k]; size_t x = (size_t)q >> 1; if (seen[x] || lvl[x] == 0) continue; seen[x] = 1; bump((int)x); if (lvl[x] >= level()) pathC++; else out.push_back(q); }
    while (!seen[(size_t)trail[--idx] >> 1]) {}
    p = trail[idx]; confl = why[(size_t)p >> 1]; seen[(size_t)p >> 1] = 0; pathC--;
  } while (pathC > 0);
  out[0] = p ^ 1; bt = 0;
  for (size_t i = 1; i < out.size(); i++) { size_t x = (size_t)out[i] >> 1; seen[x] = 0; if (lvl[x] > bt) { bt = lvl[x]; std::swap(out[1], out[i]); } }
}
int Sat::solve(const vector<int>& assume, const vector<int>& scope) {
  if (!ok) return 0;
  for (int x : heap) hpos[(size_t)x] = -1; heap.clear(); size_t open = 0; for (int x : scope) if (!as[(size_t)x]) { open++; push(x); }
  u64 start = conflicts, restart = 100, since = 0; size_t base = trail.size(); vector<int> learnt;
  for (;;) {
    int confl = propagate();
    if (confl >= 0) {
      conflicts++; since++; if (level() == 0) { ok = false; return 0; }
      int bt; analyze(confl, learnt, bt); cancel(bt);
      if (learnt.size() == 1) enqueue(learnt[0], -1); else enqueue(learnt[0], attach(learnt));
      inc *= 1 / 0.95; continue; }
    if (conflicts - start > limit) { cancel(0); return -1; }
    if (since >= restart) { since = 0; restart += restart / 2; cancel(0); continue; }
    int next = -1;
    while (level() < (int)assume.size()) {   // 가정을 차례로 결정으로 넣는다
      int p = assume[(size_t)level()]; if (v(p) > 0) { lim.push_back((int)trail.size()); continue; }
      if (v(p) < 0) { cancel(0); return 0; }
      next = p; break; }
    if (next < 0) next = pick();
    if (next < 0 && trail.size() - base < open) for (int x : scope) if (!as[(size_t)x]) { next = 2 * x + (phase[(size_t)x] ? 0 : 1); break; }   // 결정 변수가 다 정해졌는데 남은 변수(드물다)
    if (next < 0) { for (int x : scope) model[(size_t)x] = as[(size_t)x] > 0; cancel(0); return 1; }
    lim.push_back((int)trail.size()); enqueue(next, -1);
  }
}
