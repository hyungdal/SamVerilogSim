// 전체 실행: elaboration -> 시각 0 준비 -> 시뮬레이션 -> 마무리
#include "sim.h"
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
#include "net.h"
#include "sys.h"

void programExit(Scope*) { sim.finish(0); }
static Frame* procFrame(Code* c) { return newFrame(c->fi, nullptr, nullptr); }
static int runSim(ParseResult& res) {
  Elab& E = *new Elab(res); try { E.run(); } catch (CompileError&) { if (!diag.errors) diag.errors = 1; } if (diag.errors) { flushAll(); return 2; }
  Code* init = nullptr; try { for (auto& p : E.procs) if (p.kind == T::kw_var) p.c = E.initCode(p.sc); init = E.initCode(nullptr); } catch (CompileError&) { diag.errors++; } if (diag.errors) return 2; if (opt.compileOnly) return 0;
  E.running = true; tfReset(); for (auto* c : E.ctls) c->registerStatic(); gRandSeed = (int)opt.seed;
  // 시각 0의 순서는 docs/DESIGN.md 참고
  auto late = [](Resolver* r) { return r->kind == T::kw_supply0 || r->kind == T::kw_supply1 || r->kind == T::kw_tri0 || r->kind == T::kw_tri1; };
  auto start = [](const ProcDef& p) { Thread* t = newThread(p.c, 0, procFrame(p.c), nullptr); Scope* m = p.sc->modScope(); if (m->k == Scope::Program || m->isProgram) t->region = 1; startThread(t); };
  for (Resolver* r : E.resolvers) if (!late(r)) r->update();
  startThread(newThread(init, 0, procFrame(init), nullptr)); sim.drain(sim.active);
  for (CaNode* c : E.cas) c->early(); for (TranLink* t : E.trans) if (t->dly) t->fire(); for (auto& p : E.procs) if (p.kind == T::kw_assign) start(p); sim.drain(sim.active); startTiming(); sim.drain(sim.active); sim.started = true;
  for (auto& p : E.procs) if (p.push) start(p); sim.drain(sim.active); sim.drain(sim.react);
  auto rest = [&](bool comb) { for (auto& p : E.procs) { bool c = p.kind == T::kw_always_comb || p.kind == T::kw_always_latch; if (p.kind != T::kw_final && p.kind != T::kw_assign && !p.push && c == comb) start(p); } };
  rest(false); for (Resolver* r : E.resolvers) if (late(r)) r->update(); for (CaNode* c : E.cas) c->start(); rest(true);
  sim.runAll();
  int code = sim.exitCode; sim.finished = sim.halt = false; sim.region = 0; for (auto& p : E.procs) if (p.kind == T::kw_final) { Thread* t = newThread(p.c, 0, procFrame(p.c), nullptr); t->isFinal = true; startThread(t); sim.drain(sim.active); if (sim.finished) break; }
  vcdClose(); if (opt.stats) fprintf(stderr, "시각 %llu, 명령 %llu, 이벤트 %llu, NBA %llu, delta %llu\n", (unsigned long long)sim.now, (unsigned long long)sim.stInstr, (unsigned long long)sim.stEvents, (unsigned long long)sim.stNba, (unsigned long long)sim.deltas); flushAll(); return std::max(code, sim.exitCode);
}
struct Arg { ParseResult* r; int code; };
static void* entry(void* p) { Arg* a = (Arg*)p; a->code = runSim(*a->r); return nullptr; }
int simulate(ParseResult& res) {   // 함수 재귀가 깊을 수 있어 큰 스택에서 돈다
  static char buf[1 << 16]; setvbuf(stdout, buf, _IOFBF, sizeof buf); Arg a{&res, 2}; pthread_attr_t at; pthread_attr_init(&at); size_t sz = 1ull << 30; void* st = mmap(nullptr, sz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_STACK, -1, 0); if (st == MAP_FAILED) { entry(&a); fflush(nullptr); _exit(a.code); } pthread_attr_setstack(&at, st, sz); pthread_t th; if (pthread_create(&th, &at, entry, &a)) entry(&a); else pthread_join(th, nullptr); fflush(nullptr); _exit(a.code);
}
