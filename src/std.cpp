// 내장 package std: mailbox(15.4), semaphore(15.3), process(9.7).
// 껍데기는 아래 SV 소스를 사용자 코드보다 먼저 읽어 만들고, 동작은 $_로 시작하는 내부 task와 함수로 구현한다.
#include "sys.h"
#include "parser.h"
using namespace ast;

static const char* kStd = R"SV(
package std;
  class mailbox #(type T = untyped);
    function new(int bound = 0); $_mbox_new(bound); endfunction
    function int num(); return $_mbox_num(); endfunction
    task put(T message); $_mbox_put(message); endtask
    function int try_put(T message); return $_mbox_try_put(message); endfunction
    task get(ref T message); $_mbox_get(message); endtask
    function int try_get(ref T message); return $_mbox_try_get(message); endfunction
    task peek(ref T message); $_mbox_peek(message); endtask
    function int try_peek(ref T message); return $_mbox_try_peek(message); endfunction
  endclass
  class semaphore;
    function new(int keyCount = 0); $_sem_new(keyCount); endfunction
    function void put(int keyCount = 1); $_sem_put(keyCount); endfunction
    task get(int keyCount = 1); $_sem_get(keyCount); endtask
    function int try_get(int keyCount = 1); return $_sem_try_get(keyCount); endfunction
  endclass
  class process;
    typedef enum { FINISHED, RUNNING, WAITING, SUSPENDED, KILLED } state;
    local function new(); endfunction
    static function process self(); return $_proc_self(); endfunction
    function state status(); return state'($_proc_status()); endfunction
    function void kill(); $_proc_kill(); endfunction
    task await(); $_proc_await(); endtask
    function void suspend(); $_proc_suspend(); endfunction
    function void resume(); $_proc_resume(); endfunction
    function void srandom(int seed); $_proc_srandom(seed); endfunction
    function string get_randstate(); return $_proc_get_randstate(); endfunction
    function void set_randstate(string state); $_proc_set_randstate(state); endfunction
  endclass
endpackage
)SV";
bool usesStd(const string& t) {   // 내장 클래스의 이름을 쓰는 소스인지
  for (const char* w : {"mailbox", "semaphore", "process", "std"}) for (size_t n = strlen(w), p = t.find(w); p != string::npos; p = t.find(w, p + 1)) { auto id = [](char c) { return isalnum((u8)c) || c == '_' || c == '$'; }; if ((!p || !id(t[p - 1])) && (p + n >= t.size() || !id(t[p + n]))) return true; }
  return false;
}
void parseStd(ParseResult& r) { PreOut po; po.text = kStd; po.segs.push_back({0, fileId("<std>"), 1, false}); parseTokens(lex(po), r, true); r.unit = nullptr; }

// ---------------------------------------------------------------- 실행
struct SemObj : Obj { i64 count = 0; struct W { ThreadRef t; i64 n; }; std::deque<W> q; };
struct MboxObj : Obj {
  i64 bound = 0; std::deque<Value> q; struct G { ThreadRef t; Loc l; const Type* ty; bool peek; SrcLoc loc; }; std::deque<G> get; struct P { ThreadRef t; Value v; }; std::deque<P> put;
};
ClassObj::~ClassObj() { delete rs; if (native) { Obj* n = (Obj*)native; if (--n->ref == 0) delete n; } }
template <class T> static T* nat(Frame* f, SrcLoc l) { ClassObj* o = f->self; if (!o) nullDeref(l); if (!o->native) { T* t = new T; t->ref = 1; o->native = t; } return (T*)(Obj*)o->native; }
static SrcLoc userLoc(Thread* t, SrcLoc l) { if (t) for (size_t i = t->x.calls.size(); i-- > 0;) { const CallRec& c = t->x.calls[i]; if (c.pc && c.c->i[c.pc - 1].loc.file != l.file) return c.c->i[c.pc - 1].loc; } return l; }   // 메서드를 부른 자리
struct BoxEx : ValEx { Ex* e; const Type* t; BoxEx(Ex* x, const Type* y) : e(x), t(y) {} void evv(Frame* f, Value& o) override { Agg* g = new Agg(Agg::Struct); g->v.resize(2); e->evv(f, g->v[0]); g->v[1] = Value::mkInt(64, (u64)(uintptr_t)t); o = Value::mkAgg(g); } };
Ex* mkBox(Ex* e, const Type* t) { return new BoxEx(e, t); }   // 형을 정하지 않은 mailbox에는 값과 타입을 함께 넣는다
static bool take(Value& v, const Type* want, bool peek, Value& o) {   // 타입이 다르면 false
  if (!want) { if (peek) o = v; else o = std::move(v); return true; }
  const Type* t = (const Type*)(uintptr_t)v.g->v[1].a; if (!tyEquiv(t, want)) return false; o = v.g->v[0]; return true;
}
static void serve(MboxObj* m) {   // 기다린 순서대로 넣고 꺼낸다
  for (bool more = true; more;) {
    more = false;
    while (!m->put.empty() && (!m->bound || (i64)m->q.size() < m->bound)) { auto p = std::move(m->put.front()); m->put.pop_front(); if (!p.t.ok()) continue; m->q.push_back(std::move(p.v)); wake(p.t); more = true; }
    while (!m->get.empty() && !m->q.empty()) { auto g = m->get.front(); m->get.pop_front(); if (!g.t.ok()) continue; Value v; if (!take(m->q.front(), g.ty, g.peek, v)) rtError(g.loc, "mailbox: the message type differs from the variable type %s", tyName(g.ty).c_str()); else { if (!g.peek) m->q.pop_front(); storeVal(g.l, std::move(v)); } wake(g.t); more = true; } }
}
static bool full(MboxObj* m) { while (!m->put.empty() && !m->put.front().t.ok()) m->put.pop_front(); return !m->put.empty() || (m->bound && (i64)m->q.size() >= m->bound); }
static bool idle(MboxObj* m) { while (!m->get.empty() && !m->get.front().t.ok()) m->get.pop_front(); return m->get.empty(); }
static void semServe(SemObj* m) { while (!m->q.empty()) { auto w = m->q.front(); if (w.t.ok()) { if (m->count < w.n) return; m->count -= w.n; wake(w.t); } m->q.pop_front(); } }

static ProcObj* procOf(Frame* f, SrcLoc l) { ClassObj* o = f->self; if (!o) nullDeref(l); if (!o->native) rtFatal("%s: process objects can only be obtained with process::self()", locStr(l).c_str()); return (ProcObj*)(Obj*)o->native; }
static bool within(Thread* c, Thread* t) { for (; c; c = c->parent) if (c == t) return true; return false; }
static void killProc(Thread* t) {   // 자식 프로세스까지 모두 끝낸다. 지금 실행 중인 스레드는 호출에서 빠져나온 뒤에 끝난다
  vector<ThreadRef> all; std::function<void(Thread*)> go = [&](Thread* q) { all.push_back({q, q->gen}); for (Thread* c = q->firstChild; c; c = c->nextSib) go(c); }; go(t);
  bool self = sim.cur && within(sim.cur, t); for (auto& r : all) if (r.ok() && r.t != sim.cur) { if (r.t->fork && sim.cur && r.t->fork->parent == sim.cur) r.t->fork->gen = ~0u; killThread(r.t); } if (self) killSelf();
}
void Elab::stdTask(CodeGen& g, Expr* e) {
  const string n = *e->name; SrcLoc l = e->loc; Scope* s = g.sc; auto put = [&](std::function<int(Frame*, Thread*)> fn) { auto* t = new FnTask; t->loc = l; t->sc = s; t->fn = std::move(fn); emit(g, Op::Sys, l).p = t; };
  BX* a = e->a.empty() || !e->a[0] ? nullptr : bind(e->a[0], s);
  if (n == "$_mbox_new") { Ex* b = lower(a); put([=](Frame* f, Thread*) { auto* m = nat<MboxObj>(f, l); m->bound = (i32)b->ev(f).a; if (m->bound < 0) { rtError(l, "mailbox: negative bound %d", (int)m->bound); m->bound = 0; } return 0; }); return; }
  if (n == "$_mbox_put") { Ex* v = lower(a); put([=](Frame* f, Thread* t) { auto* m = nat<MboxObj>(f, l); Value x; v->evv(f, x); if (full(m)) { m->put.push_back({{t, t->gen}, std::move(x)}); return 1; } m->q.push_back(std::move(x)); serve(m); return 0; }); return; }
  if (n == "$_mbox_get" || n == "$_mbox_peek") { bool pk = n == "$_mbox_peek", un = a->ty->k == Type::Untyped; Lx* v = lowerL(a); u32 slot = a->sym->slot; put([=](Frame* f, Thread* t) {
      auto* m = nat<MboxObj>(f, l); MboxObj::G q{{t, t->gen}, {}, un ? ((RefObj*)f->s[slot].o)->ty : nullptr, pk, userLoc(t, l)}; v->loc(f, q.l); if (!idle(m) || m->q.empty()) { m->get.push_back(std::move(q)); return 1; }
      Value x; if (!take(m->q.front(), q.ty, pk, x)) { rtError(q.loc, "mailbox: the message type differs from the variable type %s", tyName(q.ty).c_str()); return 0; } if (!pk) m->q.pop_front(); storeVal(q.l, std::move(x)); serve(m); return 0; }); return; }
  if (n == "$_sem_new" || n == "$_sem_put") { Ex* c = lower(a); bool nw = n == "$_sem_new"; put([=](Frame* f, Thread* t) { auto* m = nat<SemObj>(f, l); i64 k = (i32)c->ev(f).a; if (k < 0) { rtError(userLoc(t, l), "semaphore: negative key count %d", (int)k); return 0; } if (nw) m->count = k; else { m->count += k; semServe(m); } return 0; }); return; }
  if (n == "$_sem_get") { Ex* c = lower(a); put([=](Frame* f, Thread* t) { auto* m = nat<SemObj>(f, l); i64 k = (i32)c->ev(f).a; if (k < 0) { rtError(userLoc(t, l), "semaphore: negative key count %d", (int)k); return 0; } while (!m->q.empty() && !m->q.front().t.ok()) m->q.pop_front(); if (m->q.empty() && m->count >= k) { m->count -= k; return 0; } m->q.push_back({{t, t->gen}, k}); return 1; }); return; }
  if (n == "$_proc_await") { put([=](Frame* f, Thread* t) { ProcObj* p = procOf(f, l); if (!p->t) return 0; if (p->t == t) { rtError(userLoc(t, l), "process: await() cannot wait for the calling process"); return 0; } p->waiting.push_back({t, t->gen}); return 1; }); return; }
  if (n == "$_proc_kill") { put([=](Frame* f, Thread*) { ProcObj* p = procOf(f, l); if (p->t) killProc(p->t); return 0; }); return; }
  if (n == "$_proc_suspend") { put([=](Frame* f, Thread*) { ProcObj* p = procOf(f, l); if (p->t) p->t->susp = true; return 0; }); return; }
  if (n == "$_proc_resume") { put([=](Frame* f, Thread*) { ProcObj* p = procOf(f, l); Thread* t = p->t; if (t && t->susp) { t->susp = false; if (t->pendingWake) { t->pendingWake = false; startThread(t); } } return 0; }); return; }
  if (n == "$_proc_srandom") { Ex* c = lower(a); put([=](Frame* f, Thread*) { ProcObj* p = procOf(f, l); u64 r = seedRng((u32)c->ev(f).a); if (p->t) { p->t->rng = r; p->t->rngInit = true; } else p->rng = r; return 0; }); return; }
  if (n == "$_proc_set_randstate") { Ex* c = lower(a); put([=](Frame* f, Thread* t) { ProcObj* p = procOf(f, l); Value v; u64 r; if (!rngFrom(c->evp(f, v)->str(), r)) { rtError(userLoc(t, l), "set_randstate(): invalid state string"); return 0; } if (p->t) { p->t->rng = r; p->t->rngInit = true; } else p->rng = r; return 0; }); return; }
  err(l, "unknown system task '%s'", n.c_str()); throw CompileError{};
}
Type* Elab::preludeType(const string& n, vector<BX*>&, Scope* s) {
  if (*s->modScope()->name != "std" && !(s->modScope()->k == Scope::Class && *s->modScope()->lex->name == "std")) return nullptr; if (n == "$_proc_get_randstate") return tyString; if (n != "$_proc_self") return tyInt; while (!s->cls) s = s->lex; return s->cls->ty;
}
Ex* Elab::lowerSys2(BX* b) {
  const string n = *b->name; SrcLoc l = b->loc; if (n[1] != '_') return nullptr; auto V = [&](std::function<void(Frame*, Value&)> fn) -> Ex* { auto* e = new FnEx; e->fn = std::move(fn); e->w = b->ty->w; return e; }; auto I = [&](std::function<i64(Frame*)> fn) { return V([fn](Frame* f, Value& o) { o = Value::mkInt(32, (u32)fn(f)); }); }; BX* a = b->k.empty() ? nullptr : b->k[0];
  if (n == "$_mbox_num") return I([=](Frame* f) { return (i64)nat<MboxObj>(f, l)->q.size(); });
  if (n == "$_mbox_try_put") { Ex* v = lower(a); return I([=](Frame* f) -> i64 { auto* m = nat<MboxObj>(f, l); if (full(m)) return 0; Value x; v->evv(f, x); m->q.push_back(std::move(x)); serve(m); return 1; }); }
  if (n == "$_mbox_try_get" || n == "$_mbox_try_peek") { bool pk = n == "$_mbox_try_peek", un = a->ty->k == Type::Untyped; Lx* v = lowerL(a); u32 slot = a->sym->slot; return I([=](Frame* f) -> i64 { auto* m = nat<MboxObj>(f, l); if (m->q.empty()) return 0; Value x; if (!take(m->q.front(), un ? ((RefObj*)f->s[slot].o)->ty : nullptr, pk, x)) return -1; Loc q; v->loc(f, q); if (!pk) m->q.pop_front(); storeVal(q, std::move(x)); serve(m); return 1; }); }
  if (n == "$_sem_try_get") { Ex* c = lower(a); return I([=](Frame* f) -> i64 { auto* m = nat<SemObj>(f, l); i64 k = (i32)c->ev(f).a; if (k < 0 || m->count < k) return 0; m->count -= k; return 1; }); }
  if (n == "$_proc_self") { ClassType* c = b->ty->cls; return V([=](Frame*, Value& o) { Thread* t = sim.cur; if (!t) { o = Value::mkObj(nullptr); return; } if (!t->proc) { auto* p = new ProcObj; p->ref = 1; p->t = t; t->proc = p; ClassObj* q = newObj(c); q->native = p; p->ref++; p->obj = Value::mkObj(q); } o = t->proc->obj; }); }
  if (n == "$_proc_status") return I([=](Frame* f) -> i64 { ProcObj* p = procOf(f, l); if (!p->t) return p->last == TS::Killed ? 4 : 0; return p->t->susp ? 3 : p->t == sim.cur || p->t->st != TS::Waiting ? 1 : 2; });
  if (n == "$_proc_get_randstate") return V([=](Frame* f, Value& o) { ProcObj* p = procOf(f, l); u64 r = p->rng; if (p->t) { Thread* c = sim.cur; sim.cur = p->t; r = *curRng(); sim.cur = c; } o = Value::mkStr(rngText(r)); });
  return nullptr;
}
