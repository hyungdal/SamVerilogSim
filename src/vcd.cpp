// VCD 파형 출력
#include "sys.h"
#include <time.h>

struct VcdVar { string id; Value* v; const Type* t; bool isReal; string last; };
struct VcdSig { vector<VcdVar*> vars; bool dirty = false; };
static FILE* vf = nullptr; static string vname; static bool on = true, header = false, hook = false; static vector<Signal*> dirtySigs; static std::unordered_map<Signal*, VcdSig> sigs; static vector<VcdVar*> allVars; static std::map<Value*, string> ids; static u64 lastTime = ~0ull;
struct VcdReq { vector<VcdItem> a; int lev; }; static vector<VcdReq> reqs; static std::unordered_set<const void*> seenItem;
void vcdMark(Signal* s) { auto& q = sigs[s]; if (!q.dirty) { q.dirty = true; dirtySigs.push_back(s); } }
void vcdFile(const string& n) { if (header) { rtWarn({}, "$dumpfile called after dumping started"); return; } vname = n; }
static string nextId() { static u32 n = 0; u32 k = n++; string r; do { r += (char)('!' + k % 94); k /= 94; } while (k--); return r; }
static string valStr(const VcdVar* v, int mode) {   // mode 1: x로
  if (v->isReal) return "r" + strf("%.16g", mode ? 0.0 : v->v->r) + " " + v->id; u32 w = v->t->w; if (w == 1) return string(mode ? "x" : valToBin(*v->v)) + v->id; string b = mode ? "x" : valToBin(*v->v); if (!mode) { size_t p = 0; while (p + 1 < b.size() && b[p] == b[p + 1] && b[p] != '1') p++; if (b[p] == '0' && p + 1 < b.size() && b[p + 1] == '1') p++; b.erase(0, p); } return "b" + b + " " + v->id;
}
static void stamp() { if (lastTime != sim.now) { fprintf(vf, "#%llu\n", (unsigned long long)sim.now); lastTime = sim.now; } }
static void addVar(Signal* s, Value* v, const Type* t, const string& name, const char* kind) {
  if (t->k == Type::Fixed) { for (u32 i = 0; i < t->count() && t->count() <= 4096; i++) addVar(s, &v->g->v[i], t->el, name + "[" + std::to_string(t->l <= t->r ? t->l + i : t->l - (i64)i) + "]", kind); return; }
  if (t->k == Type::Struct && t->isUnion) return; if (t->k == Type::Struct) { for (size_t i = 0; i < t->f.size(); i++) addVar(s, &v->g->v[i], t->f[i].ty, name + "." + *t->f[i].name, kind); return; } if (!t->bits() && !t->isReal()) return;
  string id; bool fresh = false; auto it = ids.find(v); if (it == ids.end()) { id = nextId(); ids[v] = id; fresh = true; } else id = it->second; string rng; if (t->k == Type::PArray) rng = " [" + std::to_string(t->el->w == 1 ? t->l : (i64)t->w - 1) + ":" + std::to_string(t->el->w == 1 ? t->r : 0) + "]"; else if (t->w > 1 && t->k != Type::Int && !t->isReal()) rng = " [" + std::to_string(t->w - 1) + ":0]";
  fprintf(vf, "$var %s %u %s %s%s%s $end\n", t->isReal() ? "real" : kind, t->isReal() ? 1 : t->w, id.c_str(), name.find('[') != string::npos ? "\\" : "", name.c_str(), rng.c_str()); if (fresh) { auto* q = new VcdVar{id, v, t, t->isReal(), ""}; allVars.push_back(q); sigs[s].vars.push_back(q); s->flags |= SF_VCD; }
}
static vector<VcdVar*> params;   // parameter는 값이 바뀌지 않으므로 정의부 뒤에 한 번만 쓴다
static void addParam(Symbol* y) {
  Type* t = y->ty; if (!t || !(t->bits() || t->isReal()) || (y->val.k != VK::Int && y->val.k != VK::Real)) return; bool r = y->val.k == VK::Real; auto* v = new VcdVar{nextId(), &y->val, t, r, ""}; params.push_back(v);
  fprintf(vf, "$var %s %u %s %s $end\n", r ? "real" : "parameter", r ? 1 : t->w, v->id.c_str(), y->name->c_str());
}
static void addSym(Symbol* y, Signal* only = nullptr) { if (y->k == Symbol::Param && y->state == 2) { addParam(y); return; } if (!y->sig || (y->k != Symbol::Var && y->k != Symbol::Net)) return; (void)only; Signal* s = y->sig; u32 lf = 0; bool part = false; i64 lsb = 0; while (s->alias) { lf += s->aLeaf; if (s->aPart) { part = true; lsb += s->aLsb; } s = s->alias; } const char* kind = y->k == Symbol::Net ? "wire" : y->ty == tyInteger || y->ty == tyInt ? "integer" : "reg"; if (y->ty->k == Type::Event) return; if (part) { static std::unordered_map<Symbol*, Signal*> shadow; Signal*& h = shadow[y]; if (!h) { h = new Signal; h->ty = y->ty; h->v = defVal(y->ty); struct Copy : Waiter { Signal *d, *s; Value* v; i64 lsb; void fire() override { Loc a; a.v = v; a.lsb = lsb; a.w = d->ty->w; a.part = true; Value t; loadVal(a, t); Loc b; b.sig = d; b.v = &d->v; b.w = d->ty->w; storeVal(b, std::move(t)); } }; auto* c = new Copy; c->d = h; c->s = s; c->v = leafValue(s, lf); c->lsb = lsb; Dep d; d.sig = s; d.l0 = d.l1 = lf; addDep(d, c); c->fire(); } addVar(h, &h->v, y->ty, *y->name, kind); return; } addVar(s, subValue(s, lf, y->ty), y->ty, *y->name, kind); }
static void dumpScope(Scope* s, int lev) {
  const char* k = s->k == Scope::Func ? (s->fn && !s->fn->isTask ? "function" : "task") : s->k == Scope::GenBlk || s->k == Scope::Block ? "begin" : s->k == Scope::Interface ? "interface" : s->k == Scope::Program ? "program" : "module"; fprintf(vf, "$scope %s %s $end\n", k, s->name ? s->name->c_str() : "unnamed"); if (!seenItem.insert(s).second) outStr(1, "VCD warning: ignoring signals in previously scanned scope " + hierName(s) + ".\n"); else for (Symbol* y : s->order) if (seenItem.insert(y).second) addSym(y); if (lev != 1) for (Scope* c : s->kids) if (c->k != Scope::Class && c->k != Scope::ClockingB && !c->automatic_ && c->name && (*c->name)[0] != '$') dumpScope(c, lev ? lev - 1 : 0); fprintf(vf, "$upscope $end\n");
}
static void step() {
  if (reqs.size() && !header) {
    header = true; if (vname.empty()) vname = opt.dumpfile; vf = fopen(vname.c_str(), "w"); if (!vf) { outStr(1, "ERROR: cannot open VCD file " + vname + "\n"); reqs.clear(); return; } outStr(1, "VCD info: dumpfile " + vname + " opened for output.\n"); time_t t = time(nullptr); string d = ctime(&t); d.pop_back(); fprintf(vf, "$date\n\t%s\n$end\n$version\n\tSamVerilogSim\n$end\n$timescale\n\t%s\n$end\n", d.c_str(), precStr(sim.prec).c_str());
    for (auto& r : reqs) { auto wrap = [&](Scope* s, const std::function<void()>& f) { vector<Scope*> up; for (Scope* q = s; q; q = q->parent) if (q->name && q->k != Scope::Unit) up.push_back(q); for (size_t i = up.size(); i-- > 0;) fprintf(vf, "$scope module %s $end\n", up[i]->name->c_str()); f(); for (size_t i = 0; i < up.size(); i++) fprintf(vf, "$upscope $end\n"); }; if (r.a.empty()) { for (Scope* s : gElab->tops) dumpScope(s, r.lev); } for (VcdItem& b : r.a) { if (b.sc) { wrap(b.sc->parent, [&] { dumpScope(b.sc, r.lev); }); continue; }
      string fn = hierName(b.sym->sc) + "." + (b.v ? b.name : *b.sym->name); if (!seenItem.insert(b.v ? (const void*)b.v : b.sym).second) { outStr(1, "VCD warning: skipping signal " + fn + ", it was previously included.\n"); continue; }
      if (b.v && b.sym->sc->syms.count(intern(b.name))) outStr(1, "VCD warning: array word " + fn + " will conflict with an escaped identifier.\n");
      wrap(b.sym->sc, [&] { if (b.v) addVar(b.sig, b.v, b.t, b.name, b.sym->k == Symbol::Net ? "wire" : "reg"); else addSym(b.sym); }); } }
    fprintf(vf, "$enddefinitions $end\n"); if (!params.empty()) { fprintf(vf, "$comment Show the parameter values. $end\n$dumpall\n"); for (auto* v : params) fprintf(vf, "%s\n", valStr(v, 0).c_str()); fprintf(vf, "$end\n"); } stamp(); fprintf(vf, "$dumpvars\n"); for (auto* v : allVars) { v->last = valStr(v, 0); fprintf(vf, "%s\n", v->last.c_str()); } fprintf(vf, "$end\n"); for (Signal* s : dirtySigs) sigs[s].dirty = false; dirtySigs.clear(); return; }
  if (!vf) return; if (on) for (Signal* s : dirtySigs) for (auto* v : sigs[s].vars) { string x = valStr(v, 0); if (x != v->last) { stamp(); fputs(x.c_str(), vf); fputc('\n', vf); v->last = std::move(x); } } for (Signal* s : dirtySigs) sigs[s].dirty = false; dirtySigs.clear();
}
void vcdVars(const vector<VcdItem>& a, int lev) { if (header) { rtWarn({}, "$dumpvars called after dumping started is ignored"); return; } reqs.push_back({a, lev}); if (!hook) { hook = true; sim.stepEnd.push_back(step); } }
void vcdCtl(int op) { if (op == 3) { if (vf) fflush(vf); return; } if (!vf) { if (op < 2) on = op; return; } if (op == 0 && on) { step(); on = false; stamp(); fprintf(vf, "$dumpoff\n"); for (auto* v : allVars) fprintf(vf, "%s\n", valStr(v, 1).c_str()); fprintf(vf, "$end\n"); } else if (op == 1 && !on) { on = true; stamp(); fprintf(vf, "$dumpon\n"); for (auto* v : allVars) { v->last = valStr(v, 0); fprintf(vf, "%s\n", v->last.c_str()); } fprintf(vf, "$end\n"); } else if (op == 2) { stamp(); fprintf(vf, "$dumpall\n"); for (auto* v : allVars) fprintf(vf, "%s\n", valStr(v, on ? 0 : 1).c_str()); fprintf(vf, "$end\n"); } }
void vcdClose() { if (!header && !reqs.empty()) step(); if (!vf) return; step(); if (lastTime != sim.now) stamp(); fclose(vf); vf = nullptr; }
