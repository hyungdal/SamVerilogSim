// 제약 풀이기가 쓰는 CDCL SAT 풀이기 (sat.cpp)
// 리터럴 = 2*변수 + (부정이면 1). 변수 0은 늘 참이라 리터럴 0은 참, 1은 거짓이다.
#pragma once
#include "common.h"

struct Sat {
  enum { True = 0, False = 1 };
  enum { Learnt = 1 << 30, LenMask = Learnt - 1 };   // 절의 길이 칸(mem[c])에 붙이는 표시: 풀이가 배운 절이다(split이 지울 수 있다)
  // 펴는 동안 넣은 절의 기록(변수 만들기, 절, link의 순서)과, 그 기록대로 넣은 뒤의 풀이기 상태. 같은 제약을 다시 펼 때 쓴다(DESIGN.md "펼친 논리식 다시 쓰기")
  struct Tape {
    vector<int> log; bool full = false, snap = false;   // full: log가 끝까지 편 한 번의 기록이다. snap: 아래 상태가 그 기록의 것이다
    vector<signed char> as; vector<int> why, uf, trail, mem, woff, wdat; size_t qh = 0; bool ok = true;
    size_t bytes() const { return (log.capacity() + why.capacity() + uf.capacity() + trail.capacity() + mem.capacity() + woff.capacity() + wdat.capacity()) * sizeof(int) + as.capacity(); }
  };
  explicit Sat(u64 seed) { reset(seed); }
  void begin(Tape* t);                            // reset 바로 뒤에 부른다. commit까지의 newVar, add, addClause, link를 t의 기록과 견준다: 같은 동안은 절을 넣지 않고, 달라지면 거기까지를 실제로 넣고 새로 기록한다
  void commit();                                  // 다 폈다. 기록과 끝까지 같았으면 그 상태를 되살린다(두 번째로 같았을 때는 실제로 넣고 상태를 떠 둔다). begin과 commit 사이에는 fixed, val, ok를 읽지 않는다
  void reset(u64 seed);                           // 비운다(잡아 둔 메모리는 다시 쓴다)
  int newVar(bool decide = true);                 // 새 변수의 양의 리터럴. decide가 false면 다른 변수가 정해지면 따라 정해지는 변수(게이트의 출력)라 결정하지 않는다
  void add(std::initializer_list<int> c);         // 절을 더한다(풀고 있지 않을 때만)
  void addClause(vector<int>& c);                 // c는 정리되어 바뀐다
  void link(int a, int b);                        // 두 리터럴의 변수를 한 묶음으로 본다
  int group(int lit);                             // 절로 이어진 변수들의 묶음(대표 변수). 묶음끼리는 따로 풀 수 있다
  void split(const vector<int>& scope);           // 한 묶음(정해지지 않은 변수 전부)을 다시 나눈다: 단위 절로 이미 참이 된 절은 더는 변수를 잇지 않는다
  int solve(const vector<int>& assume, const vector<int>& scope);   // scope(한 묶음의 변수들)만 푼다. 1: 풀림(val로 읽는다), 0: 풀 수 없음, -1: 한도를 넘어 포기
  bool val(int lit) const { return (model[(size_t)lit >> 1] != 0) != ((lit & 1) != 0); }   // 그 변수의 묶음이 마지막으로 풀린 답
  int fixed(int lit) const { size_t x = (size_t)lit >> 1; return as[x] == 0 ? -1 : (as[x] > 0) != ((lit & 1) != 0); }   // 가정 없이도 정해진 값(모르면 -1). 풀고 있지 않을 때만 쓴다
  void shuffle(const vector<int>& scope, int zero = 0);   // 다음 solve가 다른 답을 찾도록 결정 순서를 섞고 방향을 정한다. zero: 0이면 방향도 난수, 1이면 모두 0 쪽(first가 준 쪽), 2면 큰 값 쪽(first로 먼저 결정하게 한 변수만: top으로 표시한 부호 비트는 0, 나머지는 1)
  void probe(const vector<int>& want, vector<char>& got);   // 전파만으로: want를 차례로 참으로 넣어 보고 충돌하면 거짓으로 둔다(값의 한계를 싸게 구한다). 풀고 있지 않을 때만
  bool fits(const vector<int>& want);             // 전파만으로: want를 모두 참으로 넣어도 충돌이 없는가(풀리는지는 모른다). 풀고 있지 않을 때만
  bool tryLit(int lit);                           // 전파만으로: lit을 참으로 넣고 그대로 둔다(false면 충돌해서 넣지 않았다). 넣은 것은 undo로 뺀다. 풀고 있지 않을 때만, 다른 일을 하기 전에 모두 뺀다
  void undo();
  void top(int lit) { neg[(size_t)lit >> 1] |= 2; }   // 부호 비트다: shuffle의 '큰 값 쪽'(2)에서 0으로 둔다. first 뒤에 부른다
  void hint(int lit, double p) { size_t x = (size_t)lit >> 1; phase[x] = !(lit & 1); act[x] = inc * p; }   // 다음 solve가 이 변수를 먼저(p가 클수록), lit이 참인 쪽으로 결정하게 한다
  void first(int lit, double p) { size_t x = (size_t)lit >> 1; if (pri[x] < p) { dec[x] = 1; pri[x] = p; act[x] = inc * p; neg[x] = lit & 1; } }   // 게이트의 출력이어도 결정하고, 다른 변수보다 먼저(p가 클수록) 결정한다. shuffle 뒤에도 남는다
  void prio(int lit, double p) { act[(size_t)lit >> 1] = inc * p; }   // 다음 solve들이 이 변수를 먼저(p가 클수록) 결정하게 한다. 방향은 그대로 둔다
  size_t vars() const { return as.size(); }
  bool ok = true;                                 // false면 가정 없이도 풀 수 없다
  u64 conflicts = 0, limit = 400000;              // solve 한 번의 conflict 한도

 private:
  vector<int> mem; vector<vector<int>> watch;     // 절: mem[c]가 길이, 그 뒤가 리터럴. watch: 리터럴마다 그것을 지켜보는 절
  vector<signed char> as; vector<char> phase, seen, model, dec, neg; vector<int> lvl, why, trail, lim, uf, tmp; size_t qh = 0;
  vector<double> act, pri; double inc = 1; vector<int> heap, hpos; u64 rs;
  Tape* tape = nullptr; bool cmp = false; size_t cur = 0;   // cmp: 기록과 견주는 중(절을 넣지 않았다). 아니면 tape에 기록하는 중이다. cur: 견준 자리
  template <class D, class S> static void copyState(D& d, const S& s) { d.as = s.as; d.why = s.why; d.uf = s.uf; d.trail = s.trail; d.mem = s.mem; d.qh = s.qh; d.ok = s.ok; }   // Tape에 떠 두고 되살리는 상태(watch는 commit이 따로 옮긴다)
  bool tap(int head, const int* p, size_t n); void diverge(); void replay(size_t n); void addReal(vector<int>& c); void join(int a, int b);
  int v(int l) const { int a = as[(size_t)l >> 1]; return l & 1 ? -a : a; }
  int level() const { return (int)lim.size(); }
  u32 rnd();
  int root(int x); int attach(const vector<int>& c);
  void enqueue(int l, int reason); int propagate(); void analyze(int confl, vector<int>& out, int& bt); void cancel(int level, bool refill = true, bool save = true);
  void bump(int x); void up(int i); void down(int i); void push(int x); int pick();
};
