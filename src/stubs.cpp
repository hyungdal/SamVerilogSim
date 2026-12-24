// 아직 구현하지 않은 기능: 오류로 알린다
#include "sys.h"
using namespace ast;
#define NYI(l, what) do { err(l, what " is not supported yet"); throw CompileError{}; } while (0)
BX* Elab::bindRandomize(BX*, Expr* e, Scope*) { NYI(e->loc, "randomize"); }
BX* Elab::randMethod(BX* o, const string&, Expr*, Scope*) { NYI(o->loc, "random control method"); }
BX* Elab::bindClkVar(Symbol*, BX*, SrcLoc l) { NYI(l, "clocking block"); }
Ex* Elab::lowerClk(BX* b) { NYI(b->loc, "clocking block"); }
void Elab::clkDeps(BX*, vector<Dep>&) {}
BX* Elab::clkEvent(BX* b) { NYI(b->loc, "clocking block"); }
BX* Elab::seqEvent(BX* b, Scope*) { NYI(b->loc, "sequence event"); }
void Elab::clkDrive(CodeGen&, BX*, BX*, SrcLoc l) { NYI(l, "clocking drive"); }
void Elab::cycleDelay(CodeGen&, Expr*, SrcLoc l) { NYI(l, "cycle delay"); }
BX* Elab::seqMethod(Symbol*, Atom, Scope*, SrcLoc l) { NYI(l, "sequence method"); }
BX* Elab::sampledFn(Expr* e, Scope*, BX*) { NYI(e->loc, "sampled value function"); }
Type* Elab::preludeType(const string&, vector<BX*>&, Scope*) { return nullptr; }
Type* Elab::covergroupType(Symbol* y) { NYI(y->loc, "covergroup"); }
BX* Elab::coverMethod(BX* o, const string&, Expr*, Scope*) { NYI(o->loc, "covergroup"); }
BX* Elab::newCover(Type*, Expr* e, Scope*) { NYI(e->loc, "covergroup"); }
void Elab::bindAssert(Scope*, Item* it, CodeGen*) { NYI(it->loc, "concurrent assertion"); }
void Elab::bindClocking(Symbol* y) { NYI(y->loc, "clocking block"); }
void Elab::bindSpecify(Scope*, Item* it) {   // -gspecify가 없으면 Icarus처럼 경로 지연을 쓰지 않는다
  if (!opt.specify) return; for (Item* x : it->items) if (x->k == IK::SpecPath || x->k == IK::TimingCheck) { warnAt(x->loc, "%s are not supported yet and are ignored", x->k == IK::SpecPath ? "specify path delays" : "timing checks"); return; }
}
void Elab::randSeq(CodeGen&, Stmt* s) { NYI(s->loc, "randsequence"); }
Ex* Elab::lowerRandomize(BX* b) { NYI(b->loc, "randomize"); }
Ex* Elab::lowerSampled(BX* b) { warnAt(b->loc, "$sampled is not supported yet and returns the current value"); return lower(b); }
Ex* Elab::lowerSys2(BX*) { return nullptr; }
void Elab::bindDpi(FuncInfo* f) { NYI(f->decl->loc, "DPI import"); }
void Elab::waitOrder(CodeGen&, Stmt* s) { NYI(s->loc, "wait_order"); }
void Elab::assertStmt(CodeGen& g, Stmt* st) {   // 즉시 어서션
  SrcLoc l = st->loc; BX* c = toBool(bind(st->e, g.sc)); Ex* e = rdBool(g, c); emit(g, Op::JF, l).e = e; int f = here(g) - 1; if (st->s1 && st->k != SK::Cover) stmt(g, st->s1); else if (st->s1) stmt(g, st->s1); emit(g, Op::Jmp, l); int j = here(g) - 1; g.c->i[f].t = here(g);
  if (st->s2) stmt(g, st->s2); else if (st->k != SK::Cover) { auto* t = new FnTask; Scope* s = g.sc; Atom lb = st->label; t->fn = [=](Frame*, Thread*) { outStr(1, "ERROR: " + locStr(l) + ": Assertion failed" + (lb ? " (" + *lb + ")" : "") + ".\n" + strf("       Time: %llu  Scope: ", (unsigned long long)sim.now) + hierName(s) + "\n"); sim.errors++; return 0; }; emit(g, Op::Sys, l).p = t; } g.c->i[j].t = here(g);
}
// 클래스
ClassType* Elab::specialize(Symbol* s, const vector<ParamArg>*, Scope*, SrcLoc) { NYI(s->loc, "class"); }
void Elab::layout(ClassType*) {}
void Elab::queueBodies(ClassType*) {}
ClassType* Elab::builtinClass(const char*) { return nullptr; }
FuncInfo* Elab::findFunc(ClassType*, Atom) { return nullptr; }
bool Elab::isSub(const ClassType* a, const ClassType* b) { for (; a; a = a->base) if (a == b) return true; return false; }
void Elab::ctorPrologue(CodeGen&, FuncInfo*) {}
bool Elab::isSuperNew(Stmt*) { return false; }
ClassObj::~ClassObj() {}
void NewEx::evv(Frame*, Value& o) { o = Value::mkObj(nullptr); }
void NewCopyEx::evv(Frame*, Value& o) { o = Value::mkObj(nullptr); }
