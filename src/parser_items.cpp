// SystemVerilog 파서: 모듈, 클래스, 어서션, 커버리지, specify
#include "parser.h"
#include <cmath>
using namespace ast;

Item* Parser::mkI(IK k, SrcLoc l) { Item* i = new Item; i->k = k; i->loc = l; return i; }

int Parser::timeLit(SrcLoc l, const string& s) {   // "100ps" -> -10
  size_t i = 0; while (i < s.size() && isdigit((u8)s[i])) i++;
  string n = s.substr(0, i), u = s.substr(i);
  int e = n == "1" ? 0 : n == "10" ? 1 : n == "100" ? 2 : -1;
  int b = u == "s" ? 0 : u == "ms" ? -3 : u == "us" ? -6 : u == "ns" ? -9 : u == "ps" ? -12 : u == "fs" ? -15 : 1;
  if (e < 0 || b > 0) { errorAt(l, "invalid time literal '%s'", s.c_str()); return -9; }
  return e + b;
}
void Parser::directive() {
  const Token& t = toks[p++]; const string& n = *t.text;
  if (!modStack.empty() && (n == "timescale" || n == "default_nettype" || n == "resetall" || n == "unconnected_drive" || n == "nounconnected_drive")) { errorAt(t.loc, "`%s cannot be used inside a module", n.c_str()); return; }
  if (n == "timescale") {
    const string& a = *t.aux; size_t s = a.find('/');
    if (s == string::npos) { errorAt(t.loc, "malformed `timescale directive"); return; }
    unitExp = timeLit(t.loc, a.substr(0, s)); precExp = timeLit(t.loc, a.substr(s + 1)); hasTs = tsDir = true;
    if (precExp > unitExp) errorAt(t.loc, "`timescale: precision must not be coarser than the unit");
  } else if (n == "default_nettype") {
    const string& a = *t.aux; noDefNet = false;
    static const std::map<string, T> m = {{"wire", T::kw_wire}, {"tri", T::kw_tri}, {"tri0", T::kw_tri0}, {"tri1", T::kw_tri1}, {"wand", T::kw_wand}, {"triand", T::kw_triand}, {"wor", T::kw_wor}, {"trior", T::kw_trior}, {"trireg", T::kw_trireg}, {"uwire", T::kw_uwire}};
    if (a == "none") noDefNet = true; else if (m.count(a)) defNet = m.at(a); else errorAt(t.loc, "`default_nettype: invalid net type '%s'", a.c_str());
  } else if (n == "resetall") { defNet = T::kw_wire; noDefNet = false; hasTs = tsDir = false; unitExp = precExp = 0; cell = false; unconn = T::Eof; }
  else if (n == "celldefine") cell = true; else if (n == "endcelldefine") cell = false;
  else if (n == "unconnected_drive") { if (*t.aux == "pull0") unconn = T::kw_pull0; else if (*t.aux == "pull1") unconn = T::kw_pull1; else errorAt(t.loc, "`unconnected_drive: pull0 or pull1 expected"); }
  else if (n == "nounconnected_drive") unconn = T::Eof;
}
void Parser::skipTo(T t) { while (!is(t) && !is(T::Eof)) p++; need(t); }

void Parser::compilationUnit() {
  while (!is(T::Eof)) {
    switch (cur().k) {
      case T::Directive: directive(); break;
      case T::kw_module: case T::kw_macromodule: case T::kw_interface: case T::kw_program: case T::kw_package: case T::kw_checker:
        if (is(T::kw_interface) && at(1).k == T::kw_class) { moduleItem(res.unit->items, false); break; }
        { ModuleDecl* m = module(false); if (m) { m->cu = res.unit; res.modules.push_back(m); } } break;
      case T::kw_extern:
        if (at(1).k == T::kw_module || at(1).k == T::kw_macromodule || at(1).k == T::kw_interface || at(1).k == T::kw_program || at(1).k == T::kw_primitive) { p++; if (is(T::kw_primitive)) { skipTo(T::Semi); break; } module(true); break; }
        moduleItem(res.unit->items, false); break;
      case T::kw_primitive: res.modules.push_back(primitiveDecl()); break;
      case T::kw_config: { skipTo(T::kw_endconfig); if (accept(T::Colon)) p++; warnAt(loc(), "config blocks are ignored"); break; }
      case T::kw_library: skipTo(T::Semi); break;
      case T::kw_timeunit: case T::kw_timeprecision: {
        moduleItem(res.unit->items, false); if (!tsDir) { unitExp = res.unit->unitExp; precExp = res.unit->precExp; hasTs = true; } break; }   // `timescale이 먼저 나왔으면 그쪽이 우선한다 (3.14.2.3)
      default: { bool g = false; if (is(T::kw_initial) || is(T::kw_always) || is(T::kw_assign) || is(T::kw_final) || is(T::kw_generate)) errorAt(loc(), "'%s' is not allowed outside a module", tokName(cur().k)); else if (!is(T::Semi)) reqSV(loc(), "declaration outside a module"); moduleItem(res.unit->items, g); }
    }
  }
}

void Parser::attributes(size_t from, vector<Item*>& items) {   // 지나온 토큰에 붙은 속성을 읽는다. 값은 상수여야 한다 (5.12)
  vector<std::pair<vector<Token>*, SrcLoc>> v; for (size_t i = from; i < p; i++) if (toks[i].attr) { v.push_back({toks[i].attr, toks[i].loc}); toks[i].attr = nullptr; }
  for (auto& [a, l] : v) {
    Token e; e.loc = l; for (int k = 0; k < 3; k++) a->push_back(e);
    size_t save = p; toks.swap(*a); p = 0; Item* it = mkI(IK::Attr, l);
    do { ident("attribute name"); if (accept(T::Assign)) it->list.push_back(expr()); } while (accept(T::Comma));
    if (!is(T::Eof)) unexpected("',' or '*)'");
    toks.swap(*a); p = save; if (!it->list.empty()) items.push_back(it); }
}
ModuleDecl* Parser::module(bool isExtern) {
  ModuleDecl* m = new ModuleDecl; T k = cur().k; size_t p0 = p; p++;
  m->kind = k == T::kw_interface ? ModuleDecl::Interface : k == T::kw_program ? ModuleDecl::Program : k == T::kw_package ? ModuleDecl::Package : k == T::kw_checker ? ModuleDecl::Checker : ModuleDecl::Module;
  m->unitExp = unitExp; m->precExp = precExp; m->hasTimescale = hasTs; m->defaultNet = defNet; m->noDefaultNet = noDefNet; m->cell = cell; m->unconnDrive = unconn; m->fromLib = fromLib;
  if (accept(T::kw_automatic)) m->life = 2; else if (accept(T::kw_static)) m->life = 1;
  m->loc = loc(); m->name = (m->kind == ModuleDecl::Program && is(T::Semi)) ? intern("$program") : ident("module name");
  modStack.push_back(m);
  while (is(T::kw_import)) importDecl(m->headerImports);
  if (m->kind != ModuleDecl::Package) {
    if (is(T::Hash)) { p++; m->hasParamPorts = true; paramPorts(m->params); }
    if (is(T::LParen)) {
      p++;
      if (accept(T::RParen)) m->ansi = true;
      else if (is(T::DotStar) && at(1).k == T::RParen) { p += 2; m->portStar = true; }
      else {
        T a = cur().k;
        bool ansi = a == T::kw_input || a == T::kw_output || a == T::kw_inout || a == T::kw_ref || a == T::kw_const || a == T::kw_var || a == T::kw_interface || isNetKw(a) || isTypeKw(a) || a == T::kw_signed || a == T::LBrack || (a == T::Ident && looksLikeDecl(p)) || a == T::kw_virtual || a == T::kw_property || a == T::kw_sequence;
        m->ansi = ansi; if (ansi) ansiPorts(m); else nonAnsiPorts(m);
      }
    }
  }
  need(T::Semi);
  if (isExtern) { modStack.pop_back(); return nullptr; }
  T close = m->kind == ModuleDecl::Interface ? T::kw_endinterface : m->kind == ModuleDecl::Program ? T::kw_endprogram : m->kind == ModuleDecl::Package ? T::kw_endpackage : m->kind == ModuleDecl::Checker ? T::kw_endchecker : T::kw_endmodule;
  moduleItems(m->items, close);
  need(close); endLabel(m->name); modStack.pop_back(); attributes(p0, m->items);
  if (m->kind == ModuleDecl::Package) for (Item* it : m->items) if (it->k == IK::Export && !it->name) { for (size_t i = p0; i < p; i++) if (toks[i].k == T::Ident) m->refs.insert(toks[i].text); break; }
  return m;
}
void Parser::moduleItems(vector<Item*>& items, T close) {
  while (!is(close)) { if (is(T::Eof)) unexpected(tokName(close)); moduleItem(items, false); }
}

void Parser::paramPorts(vector<VarDecl*>& ps) {   // #( ... )
  need(T::LParen); if (is(T::RParen)) { reqSV(loc(), "an empty parameter port list"); p++; return; }
  bool local = false; TypeSpec* ty = nullptr; bool isType = false; T restr = T::Eof; bool first = true;
  do {
    bool kw = is(T::kw_parameter) || is(T::kw_localparam); if (first && !kw) reqSV(loc(), "a parameter port without the 'parameter' keyword"); first = false;
    if (accept(T::kw_parameter)) { local = false; ty = nullptr; isType = false; } else if (accept(T::kw_localparam)) { local = true; ty = nullptr; isType = false; }
    if (is(T::kw_type) && at(1).k != T::LParen) { p++; isType = true; restr = T::Eof; if (is(T::kw_enum) || is(T::kw_struct) || is(T::kw_union) || is(T::kw_class)) { restr = cur().k; p++; } ty = nullptr; }
    else if (!isType || isTypeKw(cur().k) || looksLikeDecl(p)) {
      if (isTypeKw(cur().k) || is(T::LBrack) || is(T::kw_signed) || is(T::kw_unsigned) || is(T::kw_virtual) || (is(T::Ident) && looksLikeDecl(p))) { if (!kw) { if (is(T::LBrack) || is(T::kw_signed) || is(T::kw_unsigned)) errorAt(loc(), "a parameter port with an implicit type needs the 'parameter' keyword"); else reqSV(loc(), "a parameter port without the 'parameter' keyword"); } ty = dataType(true); isType = false; }
    }
    VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident("parameter name"); v->isParam = true; v->isLocalParam = local; v->isParamPort = true; v->isTypeParam = isType; v->restrict_ = restr; v->type = ty;
    v->dims = unpackedDims();
    if (accept(T::Assign)) { if (isType) v->typeInit = dataType(false); else v->init = minTypMax(true); }
    else if (local) errorAt(v->loc, "localparam '%s' has no value", v->name->c_str()); else reqSV(v->loc, "a parameter without a default value");
    ps.push_back(v);
  } while (accept(T::Comma));
  need(T::RParen);
}
void Parser::paramDecl(vector<Item*>& items) {
  bool local = is(T::kw_localparam); SrcLoc l = loc(); p++;
  bool isType = false; TypeSpec* ty = nullptr; T restr = T::Eof;
  if (is(T::kw_type) && at(1).k != T::LParen) { p++; isType = true; restr = T::Eof; if (is(T::kw_enum) || is(T::kw_struct) || is(T::kw_union) || is(T::kw_class)) { restr = cur().k; p++; } }
  else if (isTypeKw(cur().k) || is(T::LBrack) || is(T::kw_signed) || is(T::kw_unsigned) || is(T::kw_virtual) || looksLikeDecl(p)) ty = dataType(true);
  do {
    VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident("parameter name"); v->isParam = true; v->isLocalParam = local; v->isTypeParam = isType; v->restrict_ = restr; v->type = ty; v->dims = unpackedDims();
    if (accept(T::Assign)) { if (isType) v->typeInit = dataType(false); else v->init = minTypMax(true); }
    else if (local || !isType) errorAt(v->loc, "parameter '%s' has no value", v->name->c_str());
    Item* it = mkI(IK::Var, l); it->name = v->name; it->var = v; items.push_back(it);
  } while (accept(T::Comma));
  need(T::Semi);
}
void Parser::ansiPorts(ModuleDecl* m) {
  Dir dir = Dir::InOut; T net = defNet; TypeSpec* ty = nullptr; bool first = true;
  for (;;) {
    VarDecl* v = new VarDecl; v->loc = loc(); v->ansiPort = true; bool dg = false, kg = false;
    Port port;
    if (is(T::Dot)) {   // .name(expr)
      p++; v->name = ident(); anyOrder(skipBal(p)); need(T::LParen); if (!is(T::RParen)) v->portExpr = expr(); need(T::RParen); v->dir = dir; port.name = v->name; port.loc = v->loc; port.e = v->portExpr; port.explicitName = true; m->ports.push_back(port);
      if (accept(T::Comma)) continue;
      need(T::RParen); return; }
    if (accept(T::kw_const)) { need(T::kw_ref); dir = Dir::ConstRef; dg = true; }
    else if (accept(T::kw_input)) { dir = Dir::In; dg = true; } else if (accept(T::kw_output)) { dir = Dir::Out; dg = true; } else if (accept(T::kw_inout)) { dir = Dir::InOut; dg = true; } else if (accept(T::kw_ref)) { dir = Dir::Ref; dg = true; }
    if (is(T::Dot) && dg) {
      p++; v->name = ident(); anyOrder(skipBal(p)); need(T::LParen); if (!is(T::RParen)) v->portExpr = expr(); need(T::RParen); v->dir = dir; port.name = v->name; port.loc = v->loc; port.e = v->portExpr; port.explicitName = true; m->ports.push_back(port);
      if (accept(T::Comma)) continue;
      need(T::RParen); return; }
    T nk = T::Eof; bool var = false;
    if (isNetKw(cur().k)) { nk = cur().k; p++; kg = true; if (accept(T::kw_vectored) || accept(T::kw_scalared)) {} } else if (accept(T::kw_var)) { var = true; kg = true; }
    if (is(T::kw_property) || is(T::kw_sequence)) { p++; }
    TypeSpec* t = nullptr; bool tg = false;
    if (isTypeKw(cur().k) || is(T::kw_signed) || is(T::kw_unsigned) || is(T::LBrack) || is(T::kw_virtual) || is(T::kw_interface) || looksLikeDecl(p)) { t = dataType(true); tg = true; }
    if (first || dg || kg || tg) {
      bool explicitTy = t && t->k != TypeSpec::Implicit; if (explicitTy && dir != Dir::Out) reqSV(v->loc, "a data type on an input or inout port");
      if (!t) { t = new TypeSpec; t->loc = loc(); }
      if (nk != T::Eof) net = nk;
      else if (var || dir == Dir::Ref || dir == Dir::ConstRef) net = T::Eof;
      else if (dir == Dir::Out && explicitTy) net = T::Eof;
      else net = defNet;
      if (explicitTy && t->k == TypeSpec::Named && !dg && !kg) { v->dirGiven = false; }
      ty = t;
    }
    v->dirGiven = dg; v->typeGiven = tg; v->explicitVar = var;
    v->name = ident("port name"); v->loc = toks[p - 1].loc; v->type = ty; v->dir = dir; v->net = net; v->dims = unpackedDims();
    if (accept(T::Assign)) { if (dir == Dir::InOut) errorAt(v->loc, "inout port '%s' cannot have a default value", v->name->c_str()); else if (dir == Dir::In) reqSV(v->loc, "a default value of an input port"); v->init = expr(); }
    port.name = v->name; port.loc = v->loc; port.d = v; m->ports.push_back(port);
    first = false;
    if (accept(T::Comma)) continue;
    need(T::RParen); return;
  }
}
void Parser::anyOrder(size_t to) { for (size_t i = p; i < to && i < toks.size(); i++) toks[i].loc.seq = 0; }   // 포트 식과 specify 블록의 이름은 뒤에서 선언해도 된다
void Parser::nonAnsiPorts(ModuleDecl* m) { { size_t q = p, d = 1; while (toks[q].k != T::Eof && d) { if (toks[q].k == T::LParen) d++; else if (toks[q].k == T::RParen) d--; q++; } anyOrder(q); }
  for (;;) {
    Port pt; pt.loc = loc();
    if (is(T::Comma) || is(T::RParen)) { m->ports.push_back(pt); }
    else if (accept(T::Dot)) { pt.name = ident(); pt.explicitName = true; need(T::LParen); if (!is(T::RParen)) pt.e = expr(); need(T::RParen); m->ports.push_back(pt); }
    else { pt.e = postfix(primary()); if (pt.e->k == EK::Ident) pt.name = pt.e->name; else if (pt.e->k != EK::Concat && pt.e->k != EK::Index && pt.e->k != EK::PartSel) fatalAt(pt.loc, "syntax error in port list"); m->ports.push_back(pt); }
    if (accept(T::Comma)) continue;
    need(T::RParen); break;
  }
  for (size_t i = 0; i < m->ports.size(); i++) for (size_t j = 0; j < i; j++) if (m->ports[i].name && m->ports[i].name == m->ports[j].name && (m->ports[i].explicitName || m->ports[j].explicitName)) { errorAt(m->ports[i].loc, "port name '%s' is used twice", m->ports[i].name->c_str()); break; }
}
void Parser::portDecl(vector<Item*>& items) {   // 비ANSI 방향 선언
  T d = cur().k; p++; Dir dir = d == T::kw_input ? Dir::In : d == T::kw_output ? Dir::Out : d == T::kw_inout ? Dir::InOut : Dir::Ref;
  T net = T::Eof; bool var = false;
  if (isNetKw(cur().k)) { net = cur().k; p++; } else if (accept(T::kw_var)) var = true;
  TypeSpec* t = nullptr;
  if (isTypeKw(cur().k) || is(T::kw_signed) || is(T::kw_unsigned) || is(T::LBrack) || looksLikeDecl(p)) t = dataType(true); else { t = new TypeSpec; t->loc = loc(); }
  if (t->k != TypeSpec::Implicit && dir != Dir::Out) reqSV(t->loc, "a data type on an input or inout port");
  do {
    VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident("port name"); v->type = t; v->dir = dir; v->explicitVar = var; v->typeGiven = t->k != TypeSpec::Implicit; v->dims = unpackedDims();
    v->net = net != T::Eof ? net : (var || (v->typeGiven && dir == Dir::Out)) ? T::Eof : defNet; v->dirGiven = true;
    v->isParamPort = net != T::Eof || var;   // 종류가 명시되었는지 표시
    if (accept(T::Assign)) v->init = expr();
    Item* it = mkI(IK::Var, v->loc); it->name = v->name; it->var = v; items.push_back(it);
  } while (accept(T::Comma));
  need(T::Semi);
}
bool Parser::isStrength(T t) {
  switch (t) {
    case T::kw_supply0: case T::kw_strong0: case T::kw_pull0: case T::kw_weak0: case T::kw_highz0: case T::kw_supply1: case T::kw_strong1: case T::kw_pull1: case T::kw_weak1: case T::kw_highz1:
    case T::kw_small: case T::kw_medium: case T::kw_large: return true;
    default: return false;
  }
}
void Parser::drive(T& s0, T& s1) {
  if (!is(T::LParen) || !isStrength(at(1).k)) return;
  p++;
  auto one = [&] { T t = cur().k; if (!isStrength(t)) unexpected("strength"); p++; string n = tokName(t); if (n.back() == '0') s0 = t; else s1 = t; };
  one(); if (accept(T::Comma)) one(); need(T::RParen);
  if (s0 == T::kw_highz0 && s1 == T::kw_highz1) errorAt(loc(), "strength (highz0, highz1) is not allowed");
}
void Parser::netDecl(vector<Item*>& items) {
  SrcLoc l = loc(); T net = cur().k; p++;
  T s0 = T::Eof, s1 = T::Eof, vs = T::Eof; drive(s0, s1);
  if (is(T::kw_vectored) || is(T::kw_scalared)) { vs = cur().k; p++; }
  TypeSpec* t;
  if (isTypeKw(cur().k) || is(T::kw_signed) || is(T::kw_unsigned) || is(T::LBrack) || looksLikeDecl(p)) t = dataType(true); else { t = new TypeSpec; t->loc = loc(); }
  vector<Expr*>* d = is(T::Hash) ? delay3() : nullptr;
  do {
    VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident("net name"); v->type = t; v->net = net; v->netDelay = d; v->str0 = s0; v->str1 = s1; v->vecscal = vs; v->dims = unpackedDims();
    if (accept(T::Assign)) v->init = expr();
    Item* it = mkI(IK::Var, l); it->name = v->name; it->var = v; items.push_back(it);
  } while (accept(T::Comma));
  need(T::Semi);
}
void Parser::varItems(vector<Item*>& items) {
  for (VarDecl* v : varDecls()) { Item* it = mkI(IK::Var, v->loc); it->name = v->name; it->var = v; items.push_back(it); }
}
Item* Parser::typedefDecl() {
  Item* it = mkI(IK::Typedef, loc()); p++;
  if ((is(T::kw_class) || is(T::kw_enum) || is(T::kw_struct) || is(T::kw_union)) && at(1).k == T::Ident && at(2).k == T::Semi) { p++; it->k = IK::FwdTypedef; it->name = ident(); p++; return it; }
  if (is(T::kw_interface) && at(1).k == T::kw_class) { p += 2; it->k = IK::FwdTypedef; it->name = ident(); need(T::Semi); return it; }
  if (is(T::Ident) && at(1).k == T::Semi) { it->k = IK::FwdTypedef; it->name = ident(); p++; return it; }
  if (is(T::kw_covergroup)) { p++; it->k = IK::FwdTypedef; it->name = ident(); need(T::Semi); return it; }
  it->type = dataType(false); it->name = ident("type name"); it->dims = unpackedDims(); need(T::Semi); return it;
}
void Parser::importDecl(vector<Item*>& items) {
  SrcLoc l = loc(); p++;
  if (is(T::String)) {   // import "DPI-C"
    string s = *cur().text; if (s != "DPI-C" && s != "DPI") errorAt(l, "expected \"DPI-C\""); p++;
    bool pure = false; if (accept(T::kw_context)) {} else if (accept(T::kw_pure)) pure = true;
    string cn; if (is(T::Ident) && at(1).k == T::Assign) { cn = *ident(); p++; }
    FuncDecl* f = function(true, false); f->dpi = true; f->isPure = false; f->cname = cn.empty() ? *f->name : cn; (void)pure;
    Item* it = mkI(IK::Func, l); it->name = f->name; it->fn = f; items.push_back(it); return;
  }
  do {
    Item* it = mkI(IK::Import, loc()); it->pkg = ident("package name"); need(T::ColonColon);
    if (accept(T::Star)) it->name = nullptr; else it->name = ident();
    items.push_back(it);
  } while (accept(T::Comma));
  need(T::Semi);
}
Item* Parser::letDecl() {
  Item* it = mkI(IK::Let, loc()); p++; it->name = ident(); if (is(T::LParen)) it->ports = tfPorts(); need(T::Assign); it->target = expr(); need(T::Semi); return it;
}
vector<PortConn> Parser::connections() {
  vector<PortConn> v; need(T::LParen);
  if (accept(T::RParen)) return v;
  bool named = is(T::Dot) || is(T::DotStar);
  for (;;) {
    PortConn c; c.loc = loc();
    if (accept(T::DotStar)) { for (auto& o : v) if (o.star) errorAt(c.loc, "only one '.*' is allowed in a port connection list"); c.star = true; v.push_back(c); }
    else if (is(T::Dot)) {
      if (!named) fatalAt(loc(), "cannot mix positional and named port connections");
      p++; c.name = ident("port name");
      if (accept(T::LParen)) { if (!is(T::RParen)) c.e = minTypMax(true); need(T::RParen); } else { c.implicit = true; c.e = mk(EK::Ident, c.loc); c.e->name = c.name; }
      v.push_back(c);
    } else {
      if (named) fatalAt(loc(), "cannot mix positional and named port connections");
      if (!is(T::Comma) && !is(T::RParen)) {
        if (is(T::kw_posedge) || is(T::kw_negedge)) { c.e = eventExpr(); } else c.e = minTypMax(true); }
      v.push_back(c);
    }
    if (accept(T::Comma)) continue;
    need(T::RParen); return v;
  }
}
void Parser::instance(vector<Item*>& items) {
  Item* it = mkI(IK::Inst, loc()); it->name = ident("module name");
  drive(it->str0, it->str1);
  if (is(T::Hash)) { if (at(1).k == T::LParen) { it->params = paramArgs(); } else { ParamArg a; p++; a.loc = loc(); a.e = delayValue(); it->params.push_back(a); } }
  do {
    InstDecl d; d.loc = loc();
    if (is(T::Ident)) { d.name = ident(); d.dims = unpackedDims(); }
    if (is(T::LParen) || !d.name) d.conns = connections(); else if (d.dims.empty()) errorAt(d.loc, "instance '%s' needs a port list in parentheses", d.name->c_str());
    it->insts.push_back(d);
  } while (accept(T::Comma));
  need(T::Semi); items.push_back(it);
}
void Parser::gate(vector<Item*>& items) {
  Item* it = mkI(IK::Gate, loc()); it->kw = cur().k; p++;
  drive(it->str0, it->str1); if (is(T::Hash)) it->delay = delay3();
  do {
    InstDecl d; d.loc = loc(); if (is(T::Ident)) { d.name = ident(); d.dims = unpackedDims(); }
    d.conns = connections(); it->insts.push_back(d);
    for (auto& c : d.conns) { if (c.name || c.star) errorAt(c.loc, "gate terminals must be connected by position"); else if (!c.e) errorAt(c.loc, "gate terminals cannot be left empty"); }
  } while (accept(T::Comma));
  need(T::Semi); items.push_back(it);
  size_t most = 2; switch (it->kw) { case T::kw_bufif0: case T::kw_bufif1: case T::kw_notif0: case T::kw_notif1: case T::kw_nmos: case T::kw_pmos: case T::kw_cmos: case T::kw_rnmos: case T::kw_rpmos: case T::kw_rcmos: most = 3; break; case T::kw_tran: case T::kw_rtran: case T::kw_pullup: case T::kw_pulldown: most = 0; break; default: break; }
  if (it->delay && it->delay->size() > most) errorAt(it->loc, "%s gates take at most %zu delay values", tokName(it->kw), most);
}

// ---------------------------------------------------------------- generate
Item* Parser::genBody() {
  struct Depth { int& d; Depth(int& x) : d(x) { d++; } ~Depth() { d--; } } depth(genDepth);
  if (is(T::kw_begin) || (is(T::Ident) && at(1).k == T::Colon && at(2).k == T::kw_begin)) {
    Item* b = mkI(IK::GenBlock, loc()); if (is(T::Ident)) { b->name = ident(); p++; b->named = true; } p++;
    if (accept(T::Colon)) { b->name = ident("block name"); b->named = true; }
    while (!is(T::kw_end)) { if (is(T::Eof)) unexpected("'end'"); moduleItem(b->items, true); }
    p++; endLabel(b->name); return b;
  }
  Item* b = mkI(IK::GenBlock, loc()); moduleItem(b->items, true);
  b->genIndex = -1;   // begin/end 없는 단일 항목
  return b;
}
Item* Parser::genIf() {
  Item* it = mkI(IK::GenIf, loc()); p++; need(T::LParen); it->cond = expr(); need(T::RParen);
  if (accept(T::Semi)) it->then_ = nullptr; else it->then_ = genBody();
  if (accept(T::kw_else)) { if (accept(T::Semi)) it->else_ = nullptr; else it->else_ = genBody(); }
  return it;
}
Item* Parser::genFor() {
  Item* it = mkI(IK::GenFor, loc()); p++; need(T::LParen); if (accept(T::kw_genvar)) it->genvarDecl = true;
  if (is(T::kw_int) || is(T::kw_integer)) fatalAt(loc(), "generate loop variable must be a genvar");
  it->name = ident("genvar"); need(T::Assign); it->init = expr(); need(T::Semi); it->cond = expr(); need(T::Semi);
  SrcLoc l = loc(); Expr* lv = is(T::PlusPlus) || is(T::MinusMinus) ? unary() : postfix(primary());
  if (isAssignOp(cur().k)) { Expr* x = mk(EK::AssignE, l); x->op = cur().k; p++; x->a = {lv, expr()}; lv = x; } else if (lv->k != EK::IncDec) unexpected("genvar assignment");
  it->step = lv; need(T::RParen);
  it->then_ = genBody(); return it;
}
Item* Parser::genCase() {
  Item* it = mkI(IK::GenCase, loc()); p++; need(T::LParen); it->cond = expr(); need(T::RParen);
  while (!accept(T::kw_endcase)) {
    GenCaseItem g{}; if (accept(T::kw_default)) accept(T::Colon); else { do g.labels.push_back(expr()); while (accept(T::Comma)); need(T::Colon); }
    if (accept(T::Semi)) g.body = nullptr; else g.body = genBody();
    it->cases.push_back(g);
  }
  return it;
}

// ---------------------------------------------------------------- 모듈 항목
void Parser::moduleItem(vector<Item*>& items, bool gen) {
  SrcLoc l = loc(); T t = cur().k;
  switch (t) {
    case T::Semi: p++; return;
    case T::Directive: directive(); return;
    case T::kw_module: case T::kw_macromodule: case T::kw_program: { if (gen || genDepth) errorAt(l, "a %s cannot be declared in a generate block", tokName(t)); else if (!modStack.empty() && modStack.back()->kind == ModuleDecl::Program) errorAt(l, "a %s cannot be declared in a program", tokName(t)); Item* it = mkI(IK::Module, l); it->mod = module(false); it->name = it->mod->name; items.push_back(it); return; }
    case T::kw_interface: if (at(1).k == T::kw_class) { p++; items.push_back(classDecl(false)); items.back()->cls->isInterface = true; return; } { Item* it = mkI(IK::Module, l); it->mod = module(false); it->name = it->mod->name; items.push_back(it); return; }
    case T::kw_checker: { Item* it = mkI(IK::Module, l); it->mod = module(false); it->name = it->mod->name; items.push_back(it); return; }
    case T::kw_parameter: case T::kw_localparam: {
      if (t == T::kw_parameter && genDepth) reqSV(l, "a parameter declaration in a generate block");
      size_t n0 = items.size(); paramDecl(items); if (genDepth || (!modStack.empty() && modStack.back()->hasParamPorts)) for (size_t i = n0; i < items.size(); i++) if (items[i]->var) items[i]->var->isLocalParam = true; return; }   // 이런 parameter는 localparam과 같다 (6.20.1, 6.20.4)
    case T::kw_input: case T::kw_output: case T::kw_inout: case T::kw_ref: portDecl(items); return;
    case T::kw_typedef: items.push_back(typedefDecl()); return;
    case T::kw_nettype: { Item* it = mkI(IK::NetType, l); p++; it->type = dataType(false); it->name = ident(); if (accept(T::kw_with)) it->target = namedTypeExpr(); need(T::Semi); items.push_back(it); return; }
    case T::kw_genvar: { p++; do { Item* it = mkI(IK::Var, l); VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident(); v->isGenvar = true; it->name = v->name; it->var = v; items.push_back(it); } while (accept(T::Comma)); need(T::Semi); return; }
    case T::kw_import: importDecl(items); return;
    case T::kw_export: {
      p++;
      if (accept(T::String)) { Item* it = mkI(IK::DpiExport, l); if (is(T::Ident) && at(1).k == T::Assign) p += 2; p++; it->name = ident(); need(T::Semi); items.push_back(it); return; }
      do { Item* it = mkI(IK::Export, l); if (accept(T::Star)) { need(T::ColonColon); need(T::Star); } else { it->pkg = ident(); need(T::ColonColon); if (accept(T::Star)) it->name = nullptr; else it->name = ident(); } items.push_back(it); } while (accept(T::Comma));
      need(T::Semi); return;
    }
    case T::kw_function: case T::kw_task: { Item* it = mkI(IK::Func, l); it->fn = function(false, false); it->name = it->fn->name; items.push_back(it); return; }
    case T::kw_extern: { p++; accept(T::kw_forkjoin); Item* it = mkI(IK::Func, l); it->fn = function(true, false); it->fn->isExtern = true; it->name = it->fn->name; items.push_back(it); return; }
    case T::kw_assign: {
      p++; Item* it = mkI(IK::ContAssign, l); drive(it->str0, it->str1); if (is(T::Hash)) it->delay = delay3();
      do { Expr* lv = lvalue(); need(T::Assign); Expr* r = expr(); it->assigns.push_back({lv, r}); } while (accept(T::Comma));
      need(T::Semi); items.push_back(it); return;
    }
    case T::kw_defparam: { p++; Item* it = mkI(IK::Defparam, l); do { Expr* lv = postfix(primary()); need(T::Assign); it->assigns.push_back({lv, minTypMax(false)}); } while (accept(T::Comma)); need(T::Semi); items.push_back(it); return; }
    case T::kw_always: case T::kw_always_comb: case T::kw_always_ff: case T::kw_always_latch: case T::kw_initial: case T::kw_final: {
      p++; Item* it = mkI(t == T::kw_initial ? IK::Initial : t == T::kw_final ? IK::Final : IK::Always, l); it->kw = t; if (is(T::Semi)) reqSV(loc(), "a null statement here"); it->body = stmt(); items.push_back(it); return; }
    case T::kw_generate: { if (gen || genDepth) errorAt(l, "generate regions cannot be nested"); p++; while (!accept(T::kw_endgenerate)) { if (is(T::Eof)) unexpected("'endgenerate'"); if (is(T::kw_begin)) items.push_back(genBody()); else moduleItem(items, true); } return; }
    case T::kw_begin: items.push_back(genBody()); if (!gen) errorAt(l, "begin/end block outside a generate construct"); return;
    case T::kw_if: items.push_back(genIf()); return;
    case T::kw_for: items.push_back(genFor()); return;
    case T::kw_case: items.push_back(genCase()); return;
    case T::kw_modport: { items.push_back(modportDecl()); return; }
    case T::kw_virtual: if (at(1).k == T::kw_class) { p++; items.push_back(classDecl(true)); return; } varItems(items); return;
    case T::kw_class: items.push_back(classDecl(false)); return;
    case T::kw_covergroup: items.push_back(covergroup()); return;
    case T::kw_property: items.push_back(propertyDecl(false)); return;
    case T::kw_sequence: items.push_back(propertyDecl(true)); return;
    case T::kw_clocking: items.push_back(clocking()); return;
    case T::kw_global: items.push_back(clocking()); return;
    case T::kw_default:
      if (at(1).k == T::kw_disable) { p += 2; need(T::kw_iff); Item* it = mkI(IK::DisableIff, l); it->cond = expr(); need(T::Semi); items.push_back(it); return; }
      if (at(1).k == T::kw_clocking && at(2).k == T::Ident && at(3).k == T::Semi) { p += 2; Item* it = mkI(IK::DefaultClocking, l); it->name = ident(); p++; items.push_back(it); return; }
      items.push_back(clocking()); return;
    case T::kw_assert: case T::kw_assume: case T::kw_cover: case T::kw_restrict: {
      if (at(1).k == T::kw_property || at(1).k == T::kw_sequence) { items.push_back(concurrentAssert()); return; }
      Item* it = mkI(IK::Always, l); it->kw = T::kw_always_comb; it->body = stmt(); it->body->deferred = true; items.push_back(it); return;   // 모듈 수준 immediate assertion
    }
    case T::kw_specify: if (genDepth) errorAt(l, "a specify block is not allowed in a generate block"); { size_t q = p; while (toks[q].k != T::Eof && toks[q].k != T::kw_endspecify) q++; anyOrder(q); } items.push_back(specify()); return;
    case T::kw_specparam: {
      if (genDepth) errorAt(l, "a specparam declaration is not allowed in a generate block");
      p++; TypeSpec* ty = nullptr; if (is(T::LBrack)) ty = dataType(true);
      do { VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident(); v->type = ty; v->isParam = v->isLocalParam = v->isSpec = true; need(T::Assign);
        if (v->name->rfind("PATHPULSE$", 0) == 0 && is(T::LParen)) { p++; v->init = minTypMax(false); if (accept(T::Comma)) minTypMax(false); need(T::RParen); } else v->init = minTypMax(false);
        Item* it = mkI(IK::Var, l); it->name = v->name; it->var = v; items.push_back(it); } while (accept(T::Comma));
      need(T::Semi); return; }
    case T::kw_alias: { p++; Item* it = mkI(IK::Alias, l); it->list.push_back(lvalue()); while (accept(T::Assign)) it->list.push_back(lvalue()); need(T::Semi); items.push_back(it); return; }
    case T::kw_let: items.push_back(letDecl()); return;
    case T::kw_bind: items.push_back(bindDecl()); return;
    case T::kw_constraint: { Item* it = mkI(IK::Constraint, l); it->cons = constraint(); it->name = it->cons->name; items.push_back(it); return; }
    case T::kw_timeunit: case T::kw_timeprecision: {
      if (gen || genDepth) errorAt(l, "'%s' is not allowed in a generate block", tokName(t)); p++; ModuleDecl* m = modStack.empty() ? res.unit : modStack.back(); if (!is(T::Time)) unexpected("time literal");
      int e = timeLit(l, *cur().text + *cur().aux); p++; (t == T::kw_timeunit ? m->unitExp : m->precExp) = e; if (t == T::kw_timeunit && !m->hasTimescale) m->precExp = std::min(m->precExp, e);
      if (accept(T::Slash)) { m->precExp = timeLit(l, *cur().text + *cur().aux); need(T::Time); } m->hasTimescale = true; need(T::Semi); return; }
    case T::SysIdent:
      if (*cur().text != "$unit") {
        Item* it = mkI(IK::ElabTask, l); it->target = postfix(primary()); need(T::Semi); items.push_back(it);
        const string& n = *it->target->name; if (n != "$error" && n != "$warning" && n != "$info" && n != "$fatal" && n != "$static_assert") fatalAt(l, "'%s' is not allowed here", n.c_str()); return; }
      varItems(items); return;
    case T::kw_and: case T::kw_nand: case T::kw_or: case T::kw_nor: case T::kw_xor: case T::kw_xnor: case T::kw_buf: case T::kw_not: case T::kw_bufif0: case T::kw_bufif1: case T::kw_notif0: case T::kw_notif1:
    case T::kw_nmos: case T::kw_pmos: case T::kw_cmos: case T::kw_rnmos: case T::kw_rpmos: case T::kw_rcmos: case T::kw_tran: case T::kw_rtran: case T::kw_tranif0: case T::kw_tranif1: case T::kw_rtranif0: case T::kw_rtranif1:
    case T::kw_pullup: case T::kw_pulldown: gate(items); return;
    case T::Ident:
      if (at(1).k == T::Colon) {
        if (at(2).k == T::kw_begin) { items.push_back(genBody()); return; }
        Atom n = ident(); p++; size_t n0 = items.size(); moduleItem(items, gen); if (items.size() > n0) { items[n0]->label = n; if (items[n0]->k == IK::Assert) items[n0]->name = n; if (items[n0]->k == IK::Always && items[n0]->body) items[n0]->body->label = n; } return;
      }
      {   // 인스턴스인지 변수 선언인지 구분
        size_t q = p + 1;
        if (toks[q].k == T::LParen) { size_t r = skipBal(q); if (isStrength(toks[q + 1].k) || toks[r].k == T::Semi || toks[r].k == T::Comma) { instance(items); return; } unexpected("module item"); }
        if (toks[q].k == T::Hash) { q++; if (toks[q].k == T::LParen) q = skipBal(q); else q++; if (toks[q].k == T::LParen) { instance(items); return; } }
        if (toks[q].k == T::Ident) { size_t r = q + 1; while (toks[r].k == T::LBrack) r = skipBal(r);
          if (toks[r].k == T::LParen) { instance(items); return; }
          while (toks[r].k == T::Comma && toks[r + 1].k == T::Ident) { r += 2; while (toks[r].k == T::LBrack) r = skipBal(r); if (toks[r].k == T::LParen) { instance(items); return; } } }
        if (toks[p + 1].k == T::Hash && toks[p + 2].k != T::LParen) {   // nettype #delay
          SrcLoc vl = loc(); TypeSpec* ts = new TypeSpec; ts->k = TypeSpec::Named; ts->loc = vl; ts->name = mk(EK::Ident, vl); ts->name->name = ident(); auto* d = delay3();
          do { VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident(); v->type = ts; v->netDelay = d; v->dims = unpackedDims(); if (accept(T::Assign)) v->init = expr(); Item* it = mkI(IK::Var, vl); it->name = v->name; it->var = v; items.push_back(it); } while (accept(T::Comma));
          need(T::Semi); return; }
      }
      if (looksLikeDecl(p)) { varItems(items); return; }
      unexpected("module item");
    default:
      if (isNetKw(t)) { netDecl(items); return; }
      if (isTypeKw(t) || t == T::kw_const || t == T::kw_var || t == T::kw_static || t == T::kw_automatic) { varItems(items); return; }
      unexpected("module item");
  }
}
Item* Parser::modportDecl() {
  Item* top = mkI(IK::GenRegion, loc()); p++;
  do {
    Item* it = mkI(IK::Modport, loc()); it->name = ident(); need(T::LParen); Dir d = Dir::InOut; int mode = 0;
    do {
      ModportPort mp{}; 
      if (accept(T::kw_input)) { d = Dir::In; mode = 0; } else if (accept(T::kw_output)) { d = Dir::Out; mode = 0; } else if (accept(T::kw_inout)) { d = Dir::InOut; mode = 0; } else if (accept(T::kw_ref)) { d = Dir::Ref; mode = 0; }
      else if (accept(T::kw_import)) mode = 1; else if (accept(T::kw_export)) mode = 2; else if (accept(T::kw_clocking)) mode = 3;
      mp.loc = loc(); mp.dir = d; mp.isImport = mode == 1; mp.isExport = mode == 2; mp.isClocking = mode == 3;
      if (is(T::kw_task) || is(T::kw_function)) { size_t s = p; FuncDecl* f = nullptr; (void)s; bool task = is(T::kw_task); p++; if (!task && (isTypeKw(cur().k) || looksLikeDecl(p))) dataType(true); f = new FuncDecl; f->name = ident(); if (is(T::LParen)) f->ports = tfPorts(); mp.name = f->name; mp.proto = f; }
      else if (accept(T::Dot)) { mp.name = ident(); need(T::LParen); if (!is(T::RParen)) mp.e = expr(); need(T::RParen); }
      else mp.name = ident();
      it->mports.push_back(mp);
    } while (accept(T::Comma));
    need(T::RParen); top->items.push_back(it);
  } while (accept(T::Comma));
  need(T::Semi); return top;
}
Item* Parser::bindDecl() {
  Item* it = mkI(IK::Bind, loc()); p++; bool s = noParam; it->target = postfix(primary()); noParam = s;
  if (accept(T::Colon)) do it->list.push_back(postfix(primary())); while (accept(T::Comma));
  vector<Item*> v; moduleItem(v, false); if (v.empty() || v[0]->k != IK::Inst) errorAt(it->loc, "bind: instantiation expected"); else it->then_ = v[0];
  return it;
}

// ---------------------------------------------------------------- 함수/태스크
vector<VarDecl*> Parser::tfPorts() {
  vector<VarDecl*> v; need(T::LParen); if (accept(T::RParen)) return v;
  Dir dir = Dir::In; TypeSpec* ty = nullptr; bool first = true;
  do {
    VarDecl* d = new VarDecl; bool dg = false; bool st = false;
    if (accept(T::kw_local)) { }
    if (accept(T::kw_const)) { need(T::kw_ref); if (accept(T::kw_static)) st = true; dir = Dir::ConstRef; dg = true; }
    else if (accept(T::kw_input)) { dir = Dir::In; dg = true; } else if (accept(T::kw_output)) { dir = Dir::Out; dg = true; } else if (accept(T::kw_inout)) { dir = Dir::InOut; dg = true; } else if (accept(T::kw_ref)) { if (accept(T::kw_static)) st = true; dir = Dir::Ref; dg = true; }
    (void)st;
    bool var = accept(T::kw_var); TypeSpec* t = nullptr;
    if (is(T::kw_property) || is(T::kw_sequence)) { p++; t = new TypeSpec; t->k = TypeSpec::Builtin; t->kw = T::kw_untyped; t->loc = loc(); }
    else if (isTypeKw(cur().k) || is(T::kw_signed) || is(T::kw_unsigned) || is(T::LBrack) || is(T::kw_virtual) || looksLikeDecl(p)) t = dataType(true);
    if (t) ty = t; else if (dg || first || var) { ty = new TypeSpec; ty->loc = loc(); }
    if (!dg && (first || t || var)) reqSV(loc(), "a task or function argument without a direction");
    first = false;
    d->loc = loc(); if (is(T::Comma) || is(T::RParen)) d->name = intern(strf("$arg%zu", v.size())); else d->name = ident("argument name");
    d->type = ty; d->dir = dir; d->dims = unpackedDims(); d->typeGiven = t != nullptr; if (!d->dims.empty()) reqSV(d->loc, "an unpacked array argument");
    if (accept(T::Assign)) d->init = exprOrType();
    v.push_back(d);
  } while (accept(T::Comma));
  need(T::RParen); return v;
}
FuncDecl* Parser::function(bool proto, bool inClass) {
  FuncDecl* f = new FuncDecl; f->isTask = is(T::kw_task); p++; f->proto = proto;
  if (is(T::Colon)) { p++; if (accept(T::kw_initial)) {} else if (accept(T::kw_extends)) {} else if (accept(T::kw_final)) f->isFinal = true; }   // 1800-2023 override 지정자
  if (accept(T::kw_automatic)) f->life = 2; else if (accept(T::kw_static)) f->life = 1;
  f->loc = loc();
  auto scoped = [&] {
    // 이름 또는 C::이름, intf.이름, new
    if (is(T::kw_new)) { f->name = intern("new"); p++; return; }
    Expr* e = mk(EK::Ident, loc()); e->name = ident("function name");
    if (is(T::Hash)) e->params = new vector<ParamArg>(paramArgs());
    while (is(T::ColonColon) || is(T::Dot)) { p++; Expr* s = mk(EK::Scope, loc()); s->a = {e}; if (accept(T::kw_new)) s->name = intern("new"); else s->name = ident(); e = s; }
    f->name = e->name; f->loc = e->loc; if (e->k == EK::Scope) { f->scope = e->a[0]; if (inClass) errorAt(f->loc, "a method declared inside a class cannot have a scope prefix"); }
  };
  if (!f->isTask) {
    if (is(T::kw_new)) {}
    else if (isTypeKw(cur().k) || is(T::LBrack) || is(T::kw_signed) || is(T::kw_unsigned) || is(T::kw_virtual)) f->ret = dataType(true);
    else if (is(T::Ident) || is(T::SysIdent) || is(T::kw_local)) {
      size_t r = skipNamedType(p); while (r && toks[r].k == T::LBrack) r = skipBal(r);
      if (r && (toks[r].k == T::Ident || toks[r].k == T::kw_new)) f->ret = dataType(false);
    }
  }
  scoped();
  if (!f->isTask && !f->ret && *f->name != "new") { f->ret = new TypeSpec; f->ret->loc = f->loc; }
  if (is(T::LParen)) {
    if (*f->name == "new" && at(1).k == T::kw_default && at(2).k == T::RParen) { p += 3; f->defaultArgs = true; }
    else f->ports = tfPorts();
  } else f->noParens = true;
  need(T::Semi);
  (void)inClass;
  if (proto) return f;
  T close = f->isTask ? T::kw_endtask : T::kw_endfunction;
  size_t ns = tfBody(f, close); if (!f->isTask && f->ports.empty()) reqSV(f->loc, "a function without arguments"); if (ns != 1) reqSV(f->loc, !ns ? "a task or function body without a statement" : "a task or function body with several statements"); need(close); endLabel(f->name);
  return f;
}
size_t Parser::tfBody(FuncDecl* f, T close) {   // 빈 문장까지 센 문장 수를 돌려준다
  bool declOk = true; size_t nulls = 0;
  while (!is(close)) {
    if (is(T::Eof)) unexpected(tokName(close));
    if (is(T::kw_input) || is(T::kw_output) || is(T::kw_inout) || is(T::kw_ref) || (is(T::kw_const) && at(1).k == T::kw_ref)) {
      if (!declOk) errorAt(loc(), "declaration must precede statements");
      Dir dir = Dir::In; if (accept(T::kw_const)) { p++; dir = Dir::ConstRef; } else { T d = cur().k; p++; dir = d == T::kw_input ? Dir::In : d == T::kw_output ? Dir::Out : d == T::kw_inout ? Dir::InOut : Dir::Ref; }
      accept(T::kw_var); TypeSpec* t = nullptr; if (isTypeKw(cur().k) || is(T::kw_signed) || is(T::LBrack) || is(T::kw_unsigned) || looksLikeDecl(p)) t = dataType(true); else { t = new TypeSpec; t->loc = loc(); }
      do { VarDecl* d = new VarDecl; d->loc = loc(); d->name = ident(); d->type = t; d->dir = dir; d->dims = unpackedDims(); d->typeGiven = t->k != TypeSpec::Implicit; if (accept(T::Assign)) d->init = expr();
        if (!f->noParens && !f->ports.empty()) errorAt(d->loc, "port declaration in the body conflicts with the port list");
        f->ports.push_back(d); } while (accept(T::Comma));
      need(T::Semi); continue;
    }
    if (isBlockDecl()) { if (!declOk) errorAt(loc(), "declaration must precede statements"); blockDecl(f->decls, f->items); continue; }
    if (is(T::Semi)) { p++; nulls++; continue; }
    declOk = false; f->body.push_back(stmt());
  }
  return f->body.size() + nulls;
}

// ---------------------------------------------------------------- 클래스
Item* Parser::classDecl(bool isVirtual) {
  Item* it = mkI(IK::Class, loc()); need(T::kw_class); ClassDecl* c = new ClassDecl; it->cls = c; c->isVirtual = isVirtual;
  if (accept(T::Colon)) { need(T::kw_final); c->isFinal = true; }
  if (accept(T::kw_automatic)) c->life = 2; else accept(T::kw_static);
  c->loc = loc(); c->name = it->name = ident("class name");
  if (is(T::Hash)) { p++; paramPorts(c->params); }
  if (accept(T::kw_extends)) {
    c->base = new TypeSpec; c->base->k = TypeSpec::Named; c->base->loc = loc(); c->base->name = namedTypeExpr();
    if (is(T::LParen)) { if (at(1).k == T::kw_default && at(2).k == T::RParen) { p += 3; c->baseArgsDefault = true; } else { Expr* e = mk(EK::Call, loc()); e->a = {nullptr}; callArgs(e); c->baseArgs.assign(e->a.begin() + 1, e->a.end()); c->hasBaseArgs = true; } }
    while (accept(T::Comma)) { TypeSpec* t = new TypeSpec; t->k = TypeSpec::Named; t->loc = loc(); t->name = namedTypeExpr(); c->implements.push_back(t); }   // interface class 다중 상속
  }
  if (accept(T::kw_implements)) do { TypeSpec* t = new TypeSpec; t->k = TypeSpec::Named; t->loc = loc(); t->name = namedTypeExpr(); c->implements.push_back(t); } while (accept(T::Comma));
  need(T::Semi);
  while (!is(T::kw_endclass)) { if (is(T::Eof)) unexpected("'endclass'"); classItem(c); }
  p++; endLabel(c->name); return it;
}
void Parser::classItem(ClassDecl* c) {
  SrcLoc l = loc(); 
  switch (cur().k) {
    case T::Semi: p++; return;
    case T::Directive: directive(); return;
    case T::kw_typedef: c->items.push_back(typedefDecl()); return;
    case T::kw_parameter: case T::kw_localparam: paramDecl(c->items); return;
    case T::kw_covergroup: c->items.push_back(covergroup()); return;
    case T::kw_class: c->items.push_back(classDecl(false)); return;
    case T::kw_let: c->items.push_back(letDecl()); return;
    default: break;
  }
  bool st = false, prot = false, loc_ = false, virt = false, rnd = false, rndc = false, cst = false, pure = false, ext = false, aut = false;
  for (;;) {
    if (accept(T::kw_static)) st = true; else if (accept(T::kw_protected)) prot = true; else if (is(T::kw_local) && at(1).k != T::ColonColon) { p++; loc_ = true; }
    else if (is(T::kw_virtual)) {
      if (at(1).k == T::kw_class) { p++; c->items.push_back(classDecl(true)); return; }
      if (at(1).k == T::kw_interface || (at(1).k == T::Ident)) break;   // virtual interface 멤버
      p++; virt = true; }
    else if (accept(T::kw_rand)) rnd = true; else if (accept(T::kw_randc)) rndc = true; else if (accept(T::kw_const)) cst = true; else if (accept(T::kw_pure)) pure = true; else if (accept(T::kw_extern)) ext = true;
    else if (accept(T::kw_automatic)) aut = true; else if (is(T::kw_var)) p++; else break;
  }
  if (is(T::kw_function) || is(T::kw_task)) {
    Item* it = mkI(IK::Func, l); FuncDecl* f = function(pure || ext, true); it->fn = f; it->name = f->name;
    if (c->isInterface && !pure) errorAt(l, "interface class methods must be pure virtual");
    f->isStatic = st; f->isProt = prot; f->isLocal = loc_; f->isVirtual = virt || pure; f->isPure = pure; f->isExtern = ext; f->cls = c; c->items.push_back(it); return;
  }
  if (is(T::kw_constraint)) { Item* it = mkI(IK::Constraint, l); it->cons = constraint(); it->cons->isStatic = st; it->cons->isExtern = ext; it->cons->pure = pure; it->name = it->cons->name; c->items.push_back(it); return; }
  if (pure || ext || virt) unexpected("method or constraint declaration");
  TypeSpec* t = dataType(false);
  do {
    VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident("property name"); v->type = t; v->isStatic = st; v->isProt = prot; v->isLocal = loc_; v->rand = rnd; v->randc = rndc; v->isConst = cst; v->life = aut ? 2 : 0;
    v->dims = unpackedDims(); if (accept(T::Assign)) v->init = expr();
    Item* it = mkI(IK::Var, v->loc); it->name = v->name; it->var = v; c->items.push_back(it);
  } while (accept(T::Comma));
  need(T::Semi);
}
ConstraintDecl* Parser::constraint() {
  ConstraintDecl* c = new ConstraintDecl; p++; if (accept(T::Colon)) { accept(T::kw_initial) || accept(T::kw_extends) || accept(T::kw_final); }
  c->loc = loc(); Expr* e = mk(EK::Ident, loc()); e->name = ident("constraint name"); if (is(T::Hash)) e->params = new vector<ParamArg>(paramArgs());
  while (accept(T::ColonColon)) { Expr* s = mk(EK::Scope, loc()); s->a = {e}; s->name = ident(); e = s; }
  c->name = e->name; if (e->k == EK::Scope) c->scope = e->a[0];
  if (accept(T::Semi)) return c;
  c->items = constraintBlock(); c->hasBody = true; return c;
}
vector<ConsItem*> Parser::constraintBlock() {
  vector<ConsItem*> v; need(T::LBrace); while (!is(T::RBrace)) { if (is(T::Eof)) unexpected("'}'"); if (accept(T::Semi)) continue; v.push_back(consItem()); } p++; return v;
}
vector<ConsItem*> Parser::consSet() { if (is(T::LBrace) && !binaryAfterBrace(toks[skipBal(p)].k)) return constraintBlock(); return {consItem()}; }   // `{a, b} == c`는 블록이 아니라 연결식이다
ConsItem* Parser::consItem() {
  ConsItem* c = new ConsItem; c->loc = loc(); c->k = ConsItem::ExprC;
  if (accept(T::kw_solve)) {
    c->k = ConsItem::Solve; do c->list.push_back(postfix(primary())); while (accept(T::Comma)); need(T::kw_before); do c->list2.push_back(postfix(primary())); while (accept(T::Comma)); need(T::Semi); return c; }
  if (is(T::kw_if)) { p++; c->k = ConsItem::IfElse; need(T::LParen); c->e = expr(); need(T::RParen); c->a = consSet(); if (accept(T::kw_else)) c->b = consSet(); return c; }
  if (is(T::kw_foreach)) { p++; c->k = ConsItem::Foreach; need(T::LParen); c->e = foreachHead(c->list); need(T::RParen); c->a = consSet(); return c; }
  if (is(T::kw_unique)) { p++; c->k = ConsItem::Unique; c->list = rangeList(); need(T::Semi); return c; }
  if (is(T::kw_disable)) { p++; need(T::kw_soft); c->k = ConsItem::DisableSoft; c->e = postfix(primary()); need(T::Semi); return c; }
  if (is(T::LBrace)) {   // 이름 없는 블록 또는 연결식
    size_t q = skipBal(p); if (toks[q].k != T::Semi && binaryAfterBrace(toks[q].k) == false) { c->k = ConsItem::Block; c->a = constraintBlock(); return c; } }
  if (accept(T::kw_soft)) c->soft = true;
  bool s = noArrow; noArrow = true; Expr* e = expr(); noArrow = s;
  if (is(T::kw_dist)) {
    Expr* d = mk(EK::Dist, loc()); p++; d->a = {e}; need(T::LBrace);
    do { Expr* it = mk(EK::Range, loc()); it->a = {accept(T::kw_default) ? mk(EK::Default, loc()) : rangeOrExpr(), nullptr}; if (is(T::ColonEq) || is(T::ColonSlash)) { it->op = cur().k; p++; it->a[1] = expr(); } d->a.push_back(it); } while (accept(T::Comma));
    need(T::RBrace); e = d;
  }
  if (accept(T::Arrow)) { c->k = ConsItem::Implies; c->e = e; c->a = consSet(); return c; }
  c->e = e; need(T::Semi); return c;
}

// ---------------------------------------------------------------- 커버그룹
Item* Parser::covergroup() {
  Item* it = mkI(IK::Covergroup, loc()); p++; CoverGroup* g = new CoverGroup; it->cg = g; g->loc = it->loc;
  if (accept(T::kw_extends)) { g->extends = ident(); g->name = it->name = g->extends; }
  else g->name = it->name = ident("covergroup name");
  if (is(T::LParen)) g->ports = tfPorts();
  if (is(T::At)) { p++; g->hasEvent = true; eventControl(g->events); }
  else if (is(T::AtAt)) { while (!is(T::Semi)) p++; }
  else if (is(T::kw_with)) { p++; need(T::kw_function); Atom n = ident(); if (*n != "sample") errorAt(loc(), "covergroup: 'sample' expected"); FuncDecl* f = new FuncDecl; f->name = n; f->ports = tfPorts(); g->sampleFn = f; }
  need(T::Semi);
  while (!is(T::kw_endgroup)) { if (is(T::Eof)) unexpected("'endgroup'"); coverItems(g); }
  p++; endLabel(g->name); return it;
}
static bool isOption(const Token& a, const Token& b) { return a.k == T::Ident && b.k == T::Dot && (*a.text == "option" || *a.text == "type_option"); }
void Parser::coverItems(CoverGroup* g) {
  if (accept(T::Semi)) return;
  if (isOption(cur(), at(1))) { bool ty = *cur().text == "type_option"; p += 2; Atom n = ident(); need(T::Assign); (ty ? g->typeOpts : g->opts).push_back({n, expr()}); need(T::Semi); return; }
  CoverPoint* c = new CoverPoint; c->loc = loc(); c->name = nullptr;
  if ((isTypeKw(cur().k) || is(T::Ident)) && !(is(T::Ident) && at(1).k == T::Colon)) c->type = dataType(false);
  if (is(T::Ident) && at(1).k == T::Colon) { c->name = ident(); p++; }
  if (accept(T::kw_coverpoint)) c->e = expr();
  else if (accept(T::kw_cross)) { c->isCross = true; do c->crossItems.push_back(postfix(primary())); while (accept(T::Comma)); }
  else unexpected("'coverpoint' or 'cross'");
  if (accept(T::kw_iff)) { need(T::LParen); c->iff = expr(); need(T::RParen); }
  if (accept(T::LBrace)) {
    while (!is(T::RBrace)) {
      if (is(T::Eof)) unexpected("'}'");
      if (accept(T::Semi)) continue;
      if (isOption(cur(), at(1))) { p += 2; Atom n = ident(); need(T::Assign); c->opts.push_back({n, expr()}); need(T::Semi); continue; }
      if (is(T::kw_function)) { function(false, false); continue; }
      c->bins.push_back(binDef(c->isCross));
    }
    p++;
    accept(T::Semi);
  } else need(T::Semi);
  g->points.push_back(c);
}
BinDef Parser::binDef(bool cross) {
  BinDef b; b.loc = loc(); if (accept(T::kw_wildcard)) b.wildcard = true;
  if (!is(T::kw_bins) && !is(T::kw_illegal_bins) && !is(T::kw_ignore_bins)) unexpected("'bins'");
  b.kind = cur().k; p++; b.name = ident("bin name");
  if (accept(T::LBrack)) { b.isArray = true; if (!is(T::RBrack)) b.arrSize = expr(); need(T::RBrack); }
  need(T::Assign);
  if (cross) { b.k = BinDef::SelExpr; b.sel = selectExpr(); }
  else if (accept(T::kw_default)) b.k = accept(T::kw_sequence) ? BinDef::DefaultSeq : BinDef::Default;
  else if (is(T::LBrace)) b.vals = rangeList();
  else if (is(T::LParen)) {
    b.k = BinDef::Trans;
    do {   // ( a => b => c[*3] )
      need(T::LParen); vector<std::tuple<vector<Expr*>, char, Expr*, Expr*>> seq;
      do {
        vector<Expr*> vs; bool si = noIndex; noIndex = false; do vs.push_back(rangeOrExpr()); while (accept(T::Comma)); noIndex = si;
        char rep = 0; Expr *lo = nullptr, *hi = nullptr;
        if (is(T::LBrack)) { p++; if (accept(T::Star)) rep = '*'; else if (accept(T::Arrow)) rep = '>'; else if (accept(T::Assign)) rep = '='; else unexpected("repetition"); lo = expr(); if (accept(T::Colon)) hi = expr(); need(T::RBrack); }
        seq.push_back({vs, rep, lo, hi});
      } while (accept(T::EqArrow));
      need(T::RParen); b.trans.push_back(seq);
    } while (accept(T::Comma));
  } else { bool s = noWith; noWith = true; b.vals = {expr()}; b.vals[0]->post = true; noWith = s; }
  if (accept(T::kw_with)) { need(T::LParen); b.with = expr(); need(T::RParen); }
  if (accept(T::kw_iff)) { need(T::LParen); b.iff = expr(); need(T::RParen); }
  need(T::Semi); return b;
}
Expr* Parser::selectExpr() {   // cross bins의 select_expression
  std::function<Expr*()> prim, andE, orE;
  prim = [&]() -> Expr* {
    SrcLoc l = loc(); Expr* r;
    if (accept(T::Not)) { r = mk(EK::Unary, l); r->op = T::Not; r->a = {prim()}; return r; }
    if (accept(T::LParen)) { r = orE(); need(T::RParen); }
    else if (accept(T::kw_binsof)) { need(T::LParen); r = mk(EK::Inside, l); r->a = {postfix(primary())}; need(T::RParen); if (accept(T::kw_intersect)) { r->post = true; for (Expr* e : rangeList()) r->a.push_back(e); } }
    else { bool s = noWith; noWith = true; r = is(T::LBrace) ? primary() : postfix(primary()); noWith = s; }
    if (accept(T::kw_with)) { need(T::LParen); Expr* w = mk(EK::Cond, l); w->a = {r, expr()}; need(T::RParen); r = w; if (accept(T::kw_matches)) w->a.push_back(expr()); }
    return r;
  };
  andE = [&] { Expr* a = prim(); while (is(T::AndAnd)) { SrcLoc l = loc(); p++; Expr* e = mk(EK::Binary, l); e->op = T::AndAnd; e->a = {a, prim()}; a = e; } return a; };
  orE = [&] { Expr* a = andE(); while (is(T::OrOr)) { SrcLoc l = loc(); p++; Expr* e = mk(EK::Binary, l); e->op = T::OrOr; e->a = {a, andE()}; a = e; } return a; };
  return orE();
}

// ---------------------------------------------------------------- 클로킹
Item* Parser::clocking() {
  Item* it = mkI(IK::Clocking, loc()); ClockingDecl* c = new ClockingDecl; it->clk = c; c->loc = it->loc;
  if (accept(T::kw_default)) c->isDefault = true; else if (accept(T::kw_global)) c->isGlobal = true;
  need(T::kw_clocking); c->name = is(T::Ident) ? ident() : nullptr; it->name = c->name;
  if (accept(T::At)) eventControl(c->events); need(T::Semi);
  auto skew = [&](T& e, Expr*& d) { if (is(T::kw_posedge) || is(T::kw_negedge) || is(T::kw_edge)) { e = cur().k; p++; } if (is(T::Hash)) { p++; d = delayValue(); } };
  while (!is(T::kw_endclocking)) {
    if (accept(T::kw_default)) {
      if (accept(T::kw_input)) skew(c->defInEdge, c->defIn);
      if (accept(T::kw_output)) skew(c->defOutEdge, c->defOut);
      need(T::Semi); continue; }
    if (is(T::kw_property)) { c->items.push_back(propertyDecl(false)); continue; } if (is(T::kw_sequence)) { c->items.push_back(propertyDecl(true)); continue; } if (is(T::kw_let)) { c->items.push_back(letDecl()); continue; }
    ClockVar v{}; bool in = false, out = false;
    if (accept(T::kw_inout)) in = out = true; else { if (accept(T::kw_input)) { in = true; skew(v.inEdge, v.inSkew); } if (accept(T::kw_output)) { out = true; skew(v.outEdge, v.outSkew); } }
    if (!in && !out) unexpected("clocking item");
    v.dir = in && out ? Dir::InOut : in ? Dir::In : Dir::Out;
    do { ClockVar w = v; w.loc = loc(); w.name = ident(); w.e = accept(T::Assign) ? expr() : nullptr; c->vars.push_back(w); } while (accept(T::Comma));
    need(T::Semi);
  }
  p++; endLabel(c->name); return it;
}

// ---------------------------------------------------------------- 어서션
PropExpr* Parser::mkP(PropExpr::K k, SrcLoc l) { PropExpr* e = new PropExpr; e->k = k; e->loc = l; return e; }
Item* Parser::propertyDecl(bool seq) {
  Item* it = mkI(seq ? IK::Sequence : IK::Property, loc()); p++; PropDecl* d = new PropDecl; it->prop = d; d->loc = it->loc; d->isSeq = seq; d->name = it->name = ident();
  if (is(T::LParen)) d->ports = tfPorts(); need(T::Semi);
  while (isBlockDecl()) { vector<VarDecl*> v = varDecls(); d->locals.insert(d->locals.end(), v.begin(), v.end()); }
  d->body = propertySpec(); accept(T::Semi); need(seq ? T::kw_endsequence : T::kw_endproperty); endLabel(d->name); return it;
}
Item* Parser::concurrentAssert() {
  Item* it = mkI(IK::Assert, loc()); it->kw = cur().k; p++; if (is(T::kw_sequence)) it->named = true; p++;
  need(T::LParen); it->pexpr = propertySpec(); need(T::RParen);
  if (it->kw == T::kw_restrict) need(T::Semi); else if (it->kw == T::kw_cover) it->pass = stmt(); else actionBlock(it->pass, it->fail);
  return it;
}
PropExpr* Parser::propertySpec() {
  SrcLoc l = loc();
  if (is(T::At)) { p++; PropExpr* c = mkP(PropExpr::Clocked, l); eventControl(c->events); c->a = {propertySpec()}; return c; }
  if (is(T::kw_disable)) { p++; need(T::kw_iff); PropExpr* c = mkP(PropExpr::DisableIff, l); need(T::LParen); c->e = expr(); need(T::RParen); c->a = {prop()}; return c; }
  return prop();
}
// 우선순위: 1 |-> 계열, 2 until/implies, 3 iff, 4 or, 5 and
PropExpr* Parser::prop(int prec) {
  PropExpr* l = propPrimary();
  for (;;) {
    SrcLoc lc = loc(); T t = cur().k; PropExpr* e;
    auto bin = [&](PropExpr::K k, int pr, bool right) -> PropExpr* { if (pr < prec) return nullptr; p++; PropExpr* x = mkP(k, lc); x->a = {l, prop(right ? pr : pr + 1)}; return x; };
    switch (t) {
      case T::OrMinusArrow: case T::OrEqArrow: e = bin(PropExpr::Implication, 1, true); if (e) e->nonOverlap = t == T::OrEqArrow; break;
      case T::HashMinusHash: case T::HashEqHash: e = bin(PropExpr::FollowedBy, 1, true); if (e) e->nonOverlap = t == T::HashEqHash; break;
      case T::kw_until: case T::kw_s_until: case T::kw_until_with: case T::kw_s_until_with: e = bin(PropExpr::Until, 2, true); if (e) { e->strong = t == T::kw_s_until || t == T::kw_s_until_with; e->withFlag = t == T::kw_until_with || t == T::kw_s_until_with; } break;
      case T::kw_implies: e = bin(PropExpr::Implies, 2, true); break;
      case T::kw_iff: e = bin(PropExpr::Iff, 3, true); break;
      case T::kw_or: e = bin(PropExpr::Or, 4, false); break;
      case T::kw_and: e = bin(PropExpr::And, 5, false); break;
      default: return l;
    }
    if (!e) return l;
    l = e;
  }
}
void Parser::cycleRange(PropExpr* e) {   // ## 다음: n, [a:b], [*], [+]
  if (accept(T::LBrack)) {
    if (accept(T::Star)) { e->lo = nullptr; e->unbounded = true; e->rep = '0'; }
    else if (accept(T::Plus)) { e->unbounded = true; e->rep = '1'; }
    else { e->lo = expr(); need(T::Colon); if (accept(T::Dollar)) e->unbounded = true; else e->hi = expr(); }
    need(T::RBrack); return;
  }
  e->lo = delayValue();
}
PropExpr* Parser::propPrimary() {
  SrcLoc l = loc(); T t = cur().k;
  auto range = [&](PropExpr* e) { if (accept(T::LBrack)) { e->lo = expr(); if (accept(T::Colon)) { if (accept(T::Dollar)) e->unbounded = true; else e->hi = expr(); } need(T::RBrack); } };
  switch (t) {
    case T::kw_not: { p++; PropExpr* e = mkP(PropExpr::Not, l); e->a = {prop(6)}; return e; }
    case T::kw_nexttime: case T::kw_s_nexttime: { p++; PropExpr* e = mkP(PropExpr::Nexttime, l); e->strong = t == T::kw_s_nexttime; range(e); e->a = {prop(6)}; return e; }
    case T::kw_always: case T::kw_s_always: { p++; PropExpr* e = mkP(PropExpr::Always, l); e->strong = t == T::kw_s_always; range(e); e->a = {prop(0)}; return e; }
    case T::kw_eventually: case T::kw_s_eventually: { p++; PropExpr* e = mkP(PropExpr::Eventually, l); e->strong = t == T::kw_s_eventually; range(e); e->a = {prop(0)}; return e; }
    case T::kw_if: { p++; PropExpr* e = mkP(PropExpr::If, l); need(T::LParen); e->e = expr(); need(T::RParen); e->a = {prop(0)}; if (accept(T::kw_else)) e->a.push_back(prop(0)); return e; }
    case T::kw_case: { p++; PropExpr* e = mkP(PropExpr::Case, l); need(T::LParen); e->e = expr(); need(T::RParen);
      while (!accept(T::kw_endcase)) { vector<Expr*> lab; if (accept(T::kw_default)) accept(T::Colon); else { do lab.push_back(expr()); while (accept(T::Comma)); need(T::Colon); } e->cases.push_back({lab, prop(0)}); accept(T::Semi); } return e; }
    case T::kw_accept_on: case T::kw_reject_on: case T::kw_sync_accept_on: case T::kw_sync_reject_on: { p++; PropExpr* e = mkP(PropExpr::AcceptOn, l); e->reject = t == T::kw_reject_on || t == T::kw_sync_reject_on; e->sync = t == T::kw_sync_accept_on || t == T::kw_sync_reject_on; need(T::LParen); e->e = expr(); need(T::RParen); e->a = {prop(0)}; return e; }
    case T::kw_strong: case T::kw_weak: { p++; PropExpr* e = mkP(t == T::kw_strong ? PropExpr::Strong : PropExpr::Weak, l); need(T::LParen); e->a = {prop(0)}; need(T::RParen); return e; }
    case T::At: { p++; PropExpr* c = mkP(PropExpr::Clocked, l); eventControl(c->events); c->a = {propPrimary()}; return c; }
    case T::kw_disable: return propertySpec();
    default: return seqExpr(1);
  }
}
PropExpr* Parser::seqExpr(int prec) {   // 1 intersect, 2 within, 3 throughout, 4 ##
  PropExpr* l;
  SrcLoc lc = loc();
  if (is(T::HashHash)) { p++; PropExpr* d = mkP(PropExpr::SeqDelay, lc); cycleRange(d); d->a = {nullptr, seqPrimary()}; l = d; }
  else l = seqPrimary();
  for (;;) {
    lc = loc(); PropExpr* e = nullptr;
    if (is(T::HashHash)) { p++; e = mkP(PropExpr::SeqDelay, lc); cycleRange(e); e->a = {l, seqPrimary()}; }
    else if (is(T::kw_throughout) && prec <= 3) { p++; e = mkP(PropExpr::Throughout, lc); e->a = {l, seqExpr(3)}; }
    else if (is(T::kw_within) && prec <= 2) { p++; e = mkP(PropExpr::Within, lc); e->a = {l, seqExpr(3)}; }
    else if (is(T::kw_intersect) && prec <= 1) { p++; e = mkP(PropExpr::SeqIntersect, lc); e->a = {l, seqExpr(2)}; }
    else return l;
    l = e;
  }
}
void Parser::seqRepeat(PropExpr*& e) {
  while (is(T::LBrack) && (at(1).k == T::Star || at(1).k == T::Arrow || at(1).k == T::Assign || at(1).k == T::Plus)) {
    PropExpr* r = mkP(PropExpr::SeqRepeat, loc()); p++;
    if (accept(T::Plus)) { r->rep = '+'; r->unbounded = true; }
    else {
      r->rep = is(T::Star) ? '*' : is(T::Arrow) ? '>' : '='; p++;
      if (is(T::RBrack)) { r->unbounded = true; }
      else { r->lo = expr(); if (accept(T::Colon)) { if (accept(T::Dollar)) r->unbounded = true; else r->hi = expr(); } }
    }
    need(T::RBrack); r->a = {e}; e = r;
  }
}
static bool isSeqTok(const Token& t) {
  switch (t.k) {
    case T::HashHash: case T::OrMinusArrow: case T::OrEqArrow: case T::HashMinusHash: case T::HashEqHash: case T::kw_and: case T::kw_or: case T::kw_not: case T::kw_intersect: case T::kw_throughout: case T::kw_within:
    case T::kw_until: case T::kw_s_until: case T::kw_until_with: case T::kw_s_until_with: case T::kw_always: case T::kw_s_always: case T::kw_eventually: case T::kw_s_eventually: case T::kw_nexttime: case T::kw_s_nexttime:
    case T::kw_first_match: case T::kw_implies: case T::kw_iff: case T::kw_if: case T::kw_disable: case T::kw_strong: case T::kw_weak: case T::kw_accept_on: case T::kw_reject_on: case T::kw_case: return true;
    default: return false;
  }
}
PropExpr* Parser::seqPrimary() {
  SrcLoc l = loc(); PropExpr* e;
  auto matchItems = [&](PropExpr* x) { while (accept(T::Comma)) { SrcLoc ml = loc(); Expr* m = lvalue(); if (isAssignOp(cur().k)) { Expr* a = mk(EK::AssignE, ml); a->op = cur().k; p++; a->a = {m, expr()}; m = a; } x->matchItems.push_back(m); } };
  if (is(T::At)) { p++; e = mkP(PropExpr::Clocked, l); eventControl(e->events); e->a = {seqExpr(1)}; return e; }
  if (is(T::kw_first_match)) { p++; need(T::LParen); e = mkP(PropExpr::FirstMatch, l); e->a = {prop(0)}; matchItems(e); need(T::RParen); seqRepeat(e); return e; }
  if (is(T::LParen)) {
    size_t q = skipBal(p); bool seq = false; int d = 0;
    for (size_t i = p; i < q && !seq; i++) {
      T k = toks[i].k;
      if (isSeqTok(toks[i])) seq = true;
      else if (k == T::LBrack && (toks[i + 1].k == T::Star || toks[i + 1].k == T::Arrow || toks[i + 1].k == T::Assign || (toks[i + 1].k == T::Plus && toks[i + 2].k == T::RBrack))) seq = true;
      else if (k == T::At && i == p + 1) seq = true;
      if (k == T::LParen || k == T::LBrace || k == T::LBrack || k == T::AposLBrace) d++; else if (k == T::RParen || k == T::RBrace || k == T::RBrack) d--;
      else if (k == T::Comma && d == 1) seq = true;
    }
    if (seq && !(binaryAfterBrace(toks[q].k) && toks[q].k != T::Quest)) {
      p++; e = propertySpec(); if (is(T::Comma)) { PropExpr* m = mkP(PropExpr::Match, l); m->a = {e}; matchItems(m); e = m; } need(T::RParen); seqRepeat(e); return e;
    }
  }
  e = mkP(PropExpr::Bool, l); e->e = expr();
  if (is(T::kw_dist)) { p++; need(T::LBrace); while (!is(T::RBrace)) p++; p++; }
  seqRepeat(e); return e;
}
bool binaryAfterBrace(T t) {
  switch (t) {
    case T::Plus: case T::Minus: case T::Star: case T::Slash: case T::Percent: case T::EqEq: case T::NotEq: case T::CaseEq: case T::CaseNe: case T::WildEq: case T::WildNe: case T::Lt: case T::Le: case T::Gt: case T::Ge:
    case T::And: case T::Or: case T::Xor: case T::Xnor: case T::AndAnd: case T::OrOr: case T::Shl: case T::Shr: case T::AShl: case T::AShr: case T::kw_inside: case T::StarStar: case T::Quest: case T::Arrow: case T::Equiv: case T::kw_dist: case T::LBrack: return true;
    default: return false;
  }
}

// ---------------------------------------------------------------- specify
Item* Parser::specify() {
  Item* sp = mkI(IK::Specify, loc()); p++;
  auto terms = [&](vector<Expr*>& v) { do v.push_back(postfix(primary())); while (accept(T::Comma)); };
  while (!is(T::kw_endspecify)) {
    SrcLoc l = loc();
    if (is(T::Eof)) unexpected("'endspecify'");
    if (accept(T::Semi)) continue;
    if (is(T::kw_specparam)) { moduleItem(sp->items, false); continue; }
    if (is(T::kw_pulsestyle_ondetect) || is(T::kw_pulsestyle_onevent) || is(T::kw_showcancelled) || is(T::kw_noshowcancelled)) { Item* it = mkI(IK::PulseStyle, l); it->kw = cur().k; p++; terms(it->list); need(T::Semi); sp->items.push_back(it); continue; }
    if (is(T::SysIdent)) {   // 타이밍 체크
      Item* it = mkI(IK::TimingCheck, l); it->name = cur().text; p++; need(T::LParen);
      for (;;) {
        if (is(T::Comma) || is(T::RParen)) it->list.push_back(nullptr);
        else {
          Expr* e = mk(EK::EdgeE, loc()); bool ed = false;
          if (is(T::kw_posedge) || is(T::kw_negedge) || is(T::kw_edge)) { e->op = cur().k; p++; ed = true; if (e->op == T::kw_edge && is(T::LBrack)) { string s; p++; while (!is(T::RBrack)) { if (is(T::Comma)) s += ','; else if (cur().text) s += *cur().text; p++; } p++; e->name = intern(s); } }
          bool sm = allowMtm; allowMtm = true; Expr* x = binary(1); if (is(T::Colon)) { p++; Expr* t2 = binary(1); need(T::Colon); Expr* t3 = binary(1); Expr* m = mk(EK::MinTypMax, l); m->a = {x, t2, t3}; x = m; } allowMtm = sm; e->a = {x};
          if (accept(T::AndAndAnd)) { e->a.push_back(expr()); ed = true; }
          it->list.push_back(ed ? e : x);
        }
        if (accept(T::Comma)) continue;
        need(T::RParen); break;
      }
      need(T::Semi); sp->items.push_back(it); continue;
    }
    Item* it = mkI(IK::SpecPath, l);
    if (accept(T::kw_if)) { need(T::LParen); it->cond = expr(); need(T::RParen); } else if (accept(T::kw_ifnone)) it->named = true;
    need(T::LParen);
    if (is(T::kw_posedge) || is(T::kw_negedge) || is(T::kw_edge)) { it->kw = cur().k; p++; }
    // 단자 목록. 극성 기호가 =>, *> 앞에 붙을 수 있다
    do { SrcLoc tl = loc(); Expr* e = mk(EK::Ident, tl); e->name = ident(); while (is(T::Dot)) { p++; Expr* m = mk(EK::Member, tl); m->a = {e}; m->name = ident(); e = m; }
      if (is(T::LBrack)) { p++; Expr* i = expr(); Expr* x = mk(EK::Index, tl); x->a = {e, i}; if (accept(T::Colon)) { x->k = EK::PartSel; x->a.push_back(expr()); } else if (accept(T::PlusColon)) { x->k = EK::PlusSel; x->a.push_back(expr()); } else if (accept(T::MinusColon)) { x->k = EK::MinusSel; x->a.push_back(expr()); } need(T::RBrack); e = x; }
      it->list.push_back(e); } while (accept(T::Comma));
    bool full = false;
    if (accept(T::PlusEq)) { need(T::Gt); it->str = "+"; } else if (accept(T::MinusEq)) { need(T::Gt); it->str = "-"; }
    else { if (accept(T::Plus)) it->str = "+"; else if (accept(T::Minus)) it->str = "-"; if (accept(T::StarArrow)) full = true; else need(T::EqArrow); }
    it->genvarDecl = full;
    if (accept(T::LParen)) {   // 데이터 의존 경로
      terms(it->list2); if (accept(T::PlusColon)) it->str = "+"; else if (accept(T::MinusColon)) it->str = "-"; else need(T::Colon);
      it->target = expr(); need(T::RParen);
    } else terms(it->list2);
    need(T::RParen); need(T::Assign);
    it->delay = new vector<Expr*>; bool par = false;
    if (is(T::LParen)) { size_t q = skipBal(p); par = toks[q].k == T::Semi; }
    if (par) { p++; do it->delay->push_back(minTypMax(false)); while (accept(T::Comma)); need(T::RParen); } else do it->delay->push_back(minTypMax(false)); while (accept(T::Comma));
    size_t n = it->delay->size(); if (n != 1 && n != 2 && n != 3 && n != 6 && n != 12) errorAt(l, "path delay must have 1, 2, 3, 6 or 12 values");
    need(T::Semi); sp->items.push_back(it);
  }
  p++; return sp;
}

// ---------------------------------------------------------------- UDP
ModuleDecl* Parser::primitiveDecl() {
  ModuleDecl* m = new ModuleDecl; m->kind = ModuleDecl::Primitive; p++; m->loc = loc(); m->name = ident("primitive name"); m->fromLib = fromLib; m->unitExp = unitExp; m->precExp = precExp; m->hasTimescale = hasTs;
  need(T::LParen); std::map<Atom, int> dirs; bool reg = false;
  auto addPort = [&](Atom n, SrcLoc l) { Port q; q.name = n; q.loc = l; m->ports.push_back(q); };
  if (is(T::kw_output) || is(T::kw_input)) {
    int d = 0; do { if (accept(T::kw_output)) { d = 2; if (accept(T::kw_reg)) reg = true; } else if (accept(T::kw_input)) d = 1; SrcLoc l = loc(); Atom n = ident(); if (d == 2 && accept(T::Assign)) { m->udpHasInit = true; Expr* e = primary(); m->udpInit = e->name->back() == '1' ? 1 : e->name->back() == '0' ? 0 : 2; } dirs[n] = d; addPort(n, l); } while (accept(T::Comma));
    need(T::RParen); need(T::Semi);
  } else {
    do { SrcLoc l = loc(); addPort(ident(), l); } while (accept(T::Comma)); need(T::RParen); need(T::Semi);
  }
  while (!is(T::kw_table)) {
    if (accept(T::kw_output)) { if (accept(T::kw_reg)) reg = true; SrcLoc l = loc(); Atom n = ident(); if (!dirs.emplace(n, 2).second) errorAt(l, "duplicate port declaration '%s'", n->c_str()); if (accept(T::Assign)) { m->udpHasInit = true; Expr* e = primary(); m->udpInit = e->name->back() == '1' ? 1 : e->name->back() == '0' ? 0 : 2; } need(T::Semi); }
    else if (accept(T::kw_input)) { do { SrcLoc l = loc(); Atom n = ident(); if (!dirs.emplace(n, 1).second) errorAt(l, "duplicate port declaration '%s'", n->c_str()); } while (accept(T::Comma)); need(T::Semi); }
    else if (accept(T::kw_reg)) { reg = true; Atom n = ident(); if (m->ports.empty() || n != m->ports[0].name) errorAt(loc(), "only the output of a primitive may be a reg"); need(T::Semi); }
    else if (accept(T::kw_initial)) { ident(); need(T::Assign); Expr* e = primary(); const string& v = *e->name; m->udpHasInit = true; m->udpInit = v.back() == '1' ? 1 : v.back() == '0' ? 0 : 2; need(T::Semi); }
    else unexpected("'table'");
  }
  p++; m->udpSeq = reg; if (m->udpHasInit && !reg) errorAt(m->loc, "only a primitive with a reg output can have an initial value"); if (is(T::kw_endtable)) errorAt(loc(), "the table of a primitive cannot be empty");
  for (size_t i = 0; i < m->ports.size(); i++) { auto it = dirs.find(m->ports[i].name); if (it == dirs.end() || (i == 0) != (it->second == 2)) errorAt(m->ports[i].loc, "primitive port '%s': the first port must be the only output", m->ports[i].name->c_str()); }
  while (!is(T::kw_endtable)) {
    UdpRow r; r.loc = loc(); vector<string> f(1);
    while (!is(T::Semi)) {
      if (is(T::Eof)) unexpected("';'");
      switch (cur().k) {
        case T::Colon: f.emplace_back(); break; case T::ColonColon: f.emplace_back(); f.emplace_back(); break;
        case T::Number: case T::Ident: for (char c : *cur().text) f.back() += tolower(c); if (cur().aux) unexpected("table symbol"); break;
        case T::Time: f.back() += *cur().text + *cur().aux; break;
        case T::Quest: f.back() += '?'; break; case T::Star: f.back() += '*'; break; case T::Minus: f.back() += '-'; break;
        case T::LParen: f.back() += '('; break; case T::RParen: f.back() += ')'; break;
        case T::ParenStarParen: default: unexpected("table symbol");
      }
      p++;
    }
    p++;
    if (f.size() != (reg ? 3u : 2u)) { errorAt(r.loc, "primitive table row has wrong number of fields"); continue; }
    size_t ni = 0; for (size_t i = 0; i < f[0].size(); i++, ni++) if (f[0][i] == '(') i = std::min(f[0].find(')', i), f[0].size() - 1);
    if (ni + 1 != m->ports.size()) { errorAt(r.loc, "primitive table row has %zu inputs, expected %zu", ni, m->ports.size() - 1); continue; }
    if (f.back().size() != 1 || (reg && f[1].size() != 1)) { errorAt(r.loc, "primitive table row must have one %s symbol", f.back().size() != 1 ? "output" : "state"); continue; }
    r.in = f[0]; r.state = reg ? f[1] : ""; r.out = f.back(); m->rows.push_back(r);
  }
  p++; need(T::kw_endprimitive); endLabel(m->name); return m;
}

void parseTokens(vector<Token> toks, ParseResult& res, bool fromLib) {
  if (!res.unit) { res.unit = new ModuleDecl; res.unit->kind = ModuleDecl::CompUnit; res.unit->name = intern("$unit"); res.units.push_back(res.unit); }
  Parser ps(std::move(toks), res); ps.fromLib = fromLib; ps.compilationUnit();
}
