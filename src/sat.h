// 제약 풀이기가 쓰는 CDCL SAT 풀이기 (sat.cpp)
// 리터럴 = 2*변수 + (부정이면 1). 변수 0은 늘 참이라 리터럴 0은 참, 1은 거짓이다.
#pragma once
#include "common.h"

struct Sat {
  enum { True = 0, False = 1 };
  explicit Sat(u64 seed) { reset(seed); }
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
  void shuffle(const vector<int>& scope, bool zero = false);   // 다음 solve가 다른 답을 찾도록 결정 방향과 순서를 섞는다. zero: 방향은 모두 0 쪽으로
  void hint(int lit, double pri) { size_t x = (size_t)lit >> 1; phase[x] = !(lit & 1); act[x] = inc * pri; }   // 다음 solve가 이 변수를 먼저(pri가 클수록), lit이 참인 쪽으로 결정하게 한다
  void first(int lit, double p) { size_t x = (size_t)lit >> 1; if (pri[x] < p) { dec[x] = 1; pri[x] = p; act[x] = inc * p; neg[x] = lit & 1; } }   // 게이트의 출력이어도 결정하고, 다른 변수보다 먼저(p가 클수록) 결정한다. shuffle 뒤에도 남는다
  void prio(int lit, double p) { act[(size_t)lit >> 1] = inc * p; }   // 다음 solve들이 이 변수를 먼저(p가 클수록) 결정하게 한다. 방향은 그대로 둔다
  size_t vars() const { return as.size(); }
  bool ok = true;                                 // false면 가정 없이도 풀 수 없다
  u64 conflicts = 0, limit = 400000;              // solve 한 번의 conflict 한도

 private:
  vector<int> mem; vector<vector<int>> watch;     // 절: mem[c]가 길이, 그 뒤가 리터럴. watch: 리터럴마다 그것을 지켜보는 절
  vector<signed char> as; vector<char> phase, seen, model, dec, neg; vector<int> lvl, why, trail, lim, uf, tmp; size_t qh = 0;
  vector<double> act, pri; double inc = 1; vector<int> heap, hpos; u64 rs;
  int v(int l) const { int a = as[(size_t)l >> 1]; return l & 1 ? -a : a; }
  int level() const { return (int)lim.size(); }
  u32 rnd();
  int root(int x); int attach(const vector<int>& c);
  void enqueue(int l, int reason); int propagate(); void analyze(int confl, vector<int>& out, int& bt); void cancel(int level);
  void bump(int x); void up(int i); void down(int i); void push(int x); int pick();
};
