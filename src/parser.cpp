// SystemVerilog 재귀 하강 파서: 식, 타입, 문장
#include "parser.h"

using namespace ast;

// ---------------------------------------------------------------- 보조
void Parser::unexpected(const char* want) {
  const Token& t = cur();
  string got = t.text && (t.k == T::Ident || t.k == T::SysIdent || t.k == T::Number) ? *t.text : tokName(t.k);
  fatalAt(t.loc, "syntax error near '%s'%s%s", got.c_str(), want ? ", expected " : "", want ? want : "");
}
Expr* Parser::mk(EK k, SrcLoc l) { Expr* e = new Expr; e->k = k; e->loc = l; return e; }
Atom Parser::ident(const char* what) {
  if (cur().k != T::Ident) unexpected(what);
  return toks[p++].text;
}
void Parser::endLabel(Atom name) {
  if (is(T::Colon) && (at(1).k == T::Ident || at(1).k == T::kw_new)) {
    p++; SrcLoc l = loc(); Atom n = cur().k == T::kw_new ? intern("new") : cur().text; p++;
    if (n != name) errorAt(l, "end label '%s' does not match '%s'", n->c_str(), name ? name->c_str() : "<unnamed>");
  }
}
size_t Parser::skipBal(size_t q) {   // 여는 괄호 위치에서 짝 다음 위치를 돌려준다
  int d = 0;
  for (; toks[q].k != T::Eof; q++) {
    switch (toks[q].k) {
      case T::LParen: case T::LBrack: case T::LBrace: case T::AposLBrace: d++; break;
      case T::RParen: case T::RBrack: case T::RBrace: if (--d == 0) return q + 1; break;
      default:;
    }
  }
  return q;
}
// 이름(#(..))(::이름..)*([..])* 다음에 식별자가 오면 선언으로 본다.
size_t Parser::skipNamedType(size_t q) {
  if (toks[q].k == T::SysIdent && *toks[q].text == "$unit") q++;
  else if (toks[q].k == T::kw_local) q++;
  else if (toks[q].k == T::Ident) q++;
  else return 0;
  for (;;) {
    if (toks[q].k == T::Hash && toks[q + 1].k == T::LParen) q = skipBal(q + 1);
    if (toks[q].k == T::ColonColon && toks[q + 1].k == T::Ident) { q += 2; continue; }
    break;
  }
  return q;
}
bool Parser::looksLikeDecl(size_t q) {
  size_t r = skipNamedType(q); if (!r) return false;
  if (toks[r].k == T::Dot && toks[r + 1].k == T::Ident && toks[r + 2].k == T::Ident) return true;  // intf.modport name
  while (toks[r].k == T::LBrack) r = skipBal(r);
  return toks[r].k == T::Ident;
}
bool Parser::isTypeKw(T t) {
  switch (t) {
    case T::kw_bit: case T::kw_logic: case T::kw_reg: case T::kw_byte: case T::kw_shortint: case T::kw_int: case T::kw_longint: case T::kw_integer: case T::kw_time:
    case T::kw_real: case T::kw_shortreal: case T::kw_realtime: case T::kw_string: case T::kw_chandle: case T::kw_event: case T::kw_void: case T::kw_struct:
    case T::kw_union: case T::kw_enum: case T::kw_type: case T::kw_untyped: return true;
    default: return false;
  }
}
bool Parser::isNetKw(T t) {
  switch (t) {
    case T::kw_wire: case T::kw_tri: case T::kw_tri0: case T::kw_tri1: case T::kw_triand: case T::kw_trior: case T::kw_trireg: case T::kw_wand: case T::kw_wor:
    case T::kw_supply0: case T::kw_supply1: case T::kw_uwire: case T::kw_interconnect: return true;
    default: return false;
  }
}

// ---------------------------------------------------------------- 타입
vector<Dim> Parser::packedDims() { vector<Dim> d; while (is(T::LBrack)) d.push_back(dim(true)); return d; }
Dim Parser::dim(bool packed) {
  Dim d; need(T::LBrack);
  if (accept(T::RBrack)) { d.k = Dim::Unsized; return d; }
  if (is(T::Star) && at(1).k == T::RBrack) { p += 2; d.k = Dim::AssocStar; return d; }
  if (is(T::Dollar) && (at(1).k == T::RBrack || at(1).k == T::Colon)) {
    p++; d.k = Dim::Queue; if (accept(T::Colon)) d.l = expr(); need(T::RBrack); return d;
  }
  if (isTypeKw(cur().k) && at(1).k != T::Apos) { d.k = Dim::AssocType; d.t = dataType(false); need(T::RBrack); return d; }
  d.l = expr();
  if (accept(T::Colon)) { d.k = Dim::Range; d.r = expr(); }
  else d.k = Dim::Size;
  need(T::RBrack);
  (void)packed;
  return d;
}
vector<Dim> Parser::unpackedDims() { vector<Dim> d; while (is(T::LBrack)) d.push_back(dim(false)); return d; }

Expr* Parser::namedTypeExpr() {
  SrcLoc l = loc(); Expr* e;
  if (is(T::SysIdent)) { e = mk(EK::Ident, l); e->name = cur().text; p++; }
  else if (is(T::kw_local)) { e = mk(EK::Ident, l); e->name = intern("local"); p++; }
  else { e = mk(EK::Ident, l); e->name = ident("type name"); }
  for (;;) {
    if (is(T::Hash) && at(1).k == T::LParen) e->params = new vector<ParamArg>(paramArgs());
    if (is(T::ColonColon)) { p++; Expr* s = mk(EK::Scope, loc()); s->a = {e}; s->name = ident(); e = s; continue; }
    return e;
  }
}
TypeSpec* Parser::dataType(bool implicitOk) {
  TypeSpec* t = new TypeSpec; t->loc = loc();
  auto sign = [&] { if (accept(T::kw_signed)) t->sign = 1; else if (accept(T::kw_unsigned)) t->sign = 2; };
  switch (cur().k) {
    case T::kw_bit: case T::kw_logic: case T::kw_reg:
      t->k = TypeSpec::Builtin; t->kw = cur().k; p++; sign(); t->packed = packedDims(); return t;
    case T::kw_byte: case T::kw_shortint: case T::kw_int: case T::kw_longint: case T::kw_integer: case T::kw_time:
      t->k = TypeSpec::Builtin; t->kw = cur().k; p++; sign();
      if (is(T::LBrack) && t->kw != T::kw_time && false) t->packed = packedDims();
      return t;
    case T::kw_real: case T::kw_shortreal: case T::kw_realtime: case T::kw_string: case T::kw_chandle: case T::kw_event: case T::kw_void: case T::kw_untyped:
      t->k = TypeSpec::Builtin; t->kw = cur().k; p++; return t;
    case T::kw_type:
      p++; t->k = TypeSpec::TypeOf; need(T::LParen); t->name = exprOrType(); need(T::RParen); return t;
    case T::kw_enum: {
      p++; t->k = TypeSpec::Enum;
      if (!is(T::LBrace)) t->base = dataType(true);
      need(T::LBrace);
      do {
        EnumItem it{}; it.loc = loc(); it.name = ident("enum name");
        if (accept(T::LBrack)) { it.lo = expr(); if (accept(T::Colon)) it.hi = expr(); need(T::RBrack); }
        if (accept(T::Assign)) it.val = expr();
        t->items.push_back(it);
      } while (accept(T::Comma));
      need(T::RBrace); t->packed = packedDims(); return t;
    }
    case T::kw_struct: case T::kw_union: {
      t->k = TypeSpec::Struct; t->isUnion = is(T::kw_union); p++;
      if (accept(T::kw_tagged)) t->tagged = true; else if (is(T::kw_soft)) { if (opt.gen < 2023) errorAt(loc(), "a soft union needs IEEE 1800-2023"); if (!t->isUnion) errorAt(loc(), "only a union can be soft"); p++; t->soft = t->isPacked = true; }
      if (accept(T::kw_packed)) { t->isPacked = true; sign(); }
      if (accept(T::kw_tagged)) t->tagged = true;
      need(T::LBrace);
      while (!is(T::RBrace)) {
        bool r = false, rc = false;
        for (;;) { if (accept(T::kw_rand)) r = true; else if (accept(T::kw_randc)) rc = true; else if (accept(T::kw_const) || accept(T::kw_var)) {} else break; }
        TypeSpec* mt = dataType(false);
        do {
          VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident("member name"); v->type = mt; v->rand = r; v->randc = rc; v->dims = unpackedDims();
          if (accept(T::Assign)) v->init = expr();
          t->members.push_back(v);
        } while (accept(T::Comma));
        need(T::Semi);
      }
      p++;
      if (t->members.empty()) errorAt(t->loc, "empty struct/union");
      t->packed = packedDims();
      return t;
    }
    case T::kw_virtual: {
      p++; accept(T::kw_interface); t->k = TypeSpec::VIntf; t->name = namedTypeExpr();
      if (accept(T::Dot)) t->modport = ident();
      return t;
    }
    case T::kw_signed: case T::kw_unsigned: case T::LBrack:
      if (!implicitOk) unexpected("data type");
      sign(); t->packed = packedDims(); return t;
    case T::kw_interface: if (implicitOk) { p++; t->k = TypeSpec::Named; t->name = nullptr; if (accept(T::Dot)) t->modport = ident(); return t; } unexpected("data type");
    case T::Ident: case T::SysIdent: case T::kw_local:
      if (cur().k == T::SysIdent && *cur().text != "$unit") break;
      t->k = TypeSpec::Named; t->name = namedTypeExpr();
      if (is(T::Dot) && at(1).k == T::Ident && at(2).k == T::Ident) { p++; t->modport = ident(); }
      t->packed = packedDims(); return t;
    default: break;
  }
  if (!implicitOk) unexpected("data type");
  return t;
}

vector<ParamArg> Parser::paramArgs() {   // #( ... )
  vector<ParamArg> v; need(T::Hash);
  if (!is(T::LParen)) { ParamArg a; a.loc = loc(); a.e = delayValue(); v.push_back(a); return v; }
  p++;
  if (accept(T::RParen)) return v;
  do {
    ParamArg a; a.loc = loc();
    if (is(T::Comma) || is(T::RParen)) { v.push_back(a); continue; }
    if (is(T::Dot)) { p++; a.name = ident(); need(T::LParen); if (!is(T::RParen)) a.e = minTypMax(true); need(T::RParen); }
    else a.e = minTypMax(true);
    v.push_back(a);
  } while (accept(T::Comma));
  need(T::RParen); return v;
}

// ---------------------------------------------------------------- 식
static int binPrec(T t) {
  switch (t) {
    case T::StarStar: return 14;
    case T::Star: case T::Slash: case T::Percent: return 13;
    case T::Plus: case T::Minus: return 12;
    case T::Shl: case T::Shr: case T::AShl: case T::AShr: return 11;
    case T::Lt: case T::Le: case T::Gt: case T::Ge: case T::kw_inside: return 10;
    case T::EqEq: case T::NotEq: case T::CaseEq: case T::CaseNe: case T::WildEq: case T::WildNe: return 9;
    case T::And: return 8;
    case T::Xor: case T::Xnor: return 7;
    case T::Or: return 6;
    case T::AndAnd: return 5;
    case T::OrOr: return 4;
    default: return 0;
  }
}
Expr* Parser::expr() {
  Expr* c = binary(1);
  if (is(T::kw_matches)) c = matchesTail(c);
  while (is(T::AndAndAnd)) { SrcLoc l = loc(); p++; Expr* r = binary(1); if (is(T::kw_matches)) r = matchesTail(r); Expr* e = mk(EK::Binary, l); e->op = T::AndAndAnd; e->a = {c, r}; c = e; }
  if (is(T::Quest)) {
    SrcLoc l = loc(); p++;
    Expr* x = expr(); need(T::Colon); Expr* y = expr();
    Expr* e = mk(EK::Cond, l); e->a = {c, x, y}; c = e;
  }
  if (is(T::Arrow) && !noArrow) { SrcLoc l = loc(); p++; Expr* r = expr(); Expr* e = mk(EK::Binary, l); e->op = T::Arrow; e->a = {c, r}; return e; }
  if (is(T::Equiv)) { SrcLoc l = loc(); p++; Expr* r = expr(); Expr* e = mk(EK::Binary, l); e->op = T::Equiv; e->a = {c, r}; return e; }
  return c;
}
Expr* Parser::pattern() {
  SrcLoc l = loc();
  if (accept(T::DotStar)) return mk(EK::Star, l);
  if (accept(T::Dot)) { Expr* e = mk(EK::Empty, l); e->name = ident(); return e; }
  if (accept(T::kw_tagged)) { Expr* e = mk(EK::Tagged, l); e->name = ident(); if (!is(T::RParen) && !is(T::AndAndAnd) && !is(T::Colon) && !is(T::Comma) && !is(T::RBrace) && !is(T::Quest)) e->a = {pattern()}; return e; }
  if (accept(T::LParen)) { Expr* e = pattern(); need(T::RParen); return e; }
  if (is(T::AposLBrace)) {
    p++; Expr* e = mk(EK::Pattern, l); e->post = true;   // post: 내부 원소가 pattern
    do { Expr* key = nullptr; if (is(T::Ident) && at(1).k == T::Colon) { key = mk(EK::Ident, loc()); key->name = ident(); p++; } e->a.push_back(key); e->a.push_back(pattern()); } while (accept(T::Comma));
    need(T::RBrace); return e;
  }
  return binary(1);
}
Expr* Parser::matchesTail(Expr* l) { Expr* e = mk(EK::Matches, loc()); p++; e->a = {l, pattern()}; return e; }

vector<Expr*> Parser::rangeList() {   // { a, [b:c], ... }
  vector<Expr*> v; need(T::LBrace);
  if (accept(T::RBrace)) return v;
  do v.push_back(rangeOrExpr()); while (accept(T::Comma));
  need(T::RBrace); return v;
}
Expr* Parser::rangeOrExpr() {
  if (is(T::LBrack)) {
    Expr* e = mk(EK::Range, loc()); p++;
    Expr* lo = expr(); need2(T::Colon);
    Expr* hi = expr(); need(T::RBrack); e->a = {lo, hi}; return e;
  }
  return expr();
}
Expr* Parser::binary(int minPrec) {
  Expr* l = unary();
  for (;;) {
    T t = cur().k; int pr = binPrec(t);
    if (!pr || pr < minPrec) return l;
    if (t == T::Le && noLe) return l;
    SrcLoc lc = loc(); p++;
    if (t == T::kw_inside) { Expr* e = mk(EK::Inside, lc); e->a = {l}; for (Expr* x : rangeList()) e->a.push_back(x); l = e; continue; }
    Expr* r = binary(pr + 1);
    Expr* e = mk(EK::Binary, lc); e->op = t; e->a = {l, r}; l = e;
  }
}
Expr* Parser::unary() {
  SrcLoc l = loc(); T t = cur().k;
  switch (t) {
    case T::Plus: case T::Minus: case T::Not: case T::Tilde: case T::And: case T::Nand: case T::Or: case T::Nor: case T::Xor: case T::Xnor: {
      p++; if (t == T::Tilde && (is(T::And) || is(T::Or) || is(T::Xor))) errorAt(l, "'~' '%s' is not a valid operator, use '~%s'", tokName(cur().k), tokName(cur().k));
      Expr* e = mk(EK::Unary, l); e->op = t; e->a = {unary()}; return e; }
    case T::PlusPlus: case T::MinusMinus: { p++; Expr* e = mk(EK::IncDec, l); e->op = t; e->a = {unary()}; return e; }
    default: return postfix(primary());
  }
}
Expr* Parser::postfix(Expr* e, bool noParams) {
  for (;;) {
    SrcLoc l = loc();
    switch (cur().k) {
      case T::Dot: {
        if (at(1).k == T::Star) return e;
        p++; Expr* m = mk(EK::Member, l); m->a = {e};
        if (is(T::kw_new)) { p++; m->name = intern("new"); }
        else if (is(T::kw_super)) { p++; m->k = EK::Super; m->a.clear(); }
        else if (is(T::kw_and) || is(T::kw_or) || is(T::kw_xor) || is(T::kw_unique)) { m->name = intern(tokName(cur().k)); p++; }
        else { m->escaped = cur().escaped; m->name = ident("member name"); }
        e = m; break;
      }
      case T::ColonColon: { p++; Expr* s = mk(EK::Scope, l); s->a = {e}; if (is(T::kw_new)) { p++; s->name = intern("new"); } else s->name = ident(); if (is(T::Hash) && at(1).k == T::LParen) s->params = new vector<ParamArg>(paramArgs()); e = s; break; }
      case T::LBrack: {
        if (noIndex) return e;
        if (at(1).k == T::Star || at(1).k == T::Arrow || (at(1).k == T::Assign) || (at(1).k == T::Plus && at(2).k == T::RBrack)) return e;   // SVA 반복
        p++; if (is(T::RBrack)) unexpected("index expression");
        Expr* i = expr(); Expr* x;
        if (accept(T::Colon)) { x = mk(EK::PartSel, l); x->a = {e, i, expr()}; }
        else if (accept(T::PlusColon)) { x = mk(EK::PlusSel, l); x->a = {e, i, expr()}; }
        else if (accept(T::MinusColon)) { x = mk(EK::MinusSel, l); x->a = {e, i, expr()}; }
        else { x = mk(EK::Index, l); x->a = {e, i}; }
        need(T::RBrack); e = x; break;
      }
      case T::LParen: {
        if (e->k != EK::Ident && e->k != EK::Member && e->k != EK::Scope) return e;
        if (e->paren) return e;
        Expr* c = mk(EK::Call, e->loc); c->a = {e}; callArgs(c); e = c; break;
      }
      case T::Apos: {
        if (at(1).k != T::LParen) return e;
        p += 2; Expr* c = mk(EK::Cast, l); c->a = {expr(), e}; need(T::RParen); e = c; break;   // a[1]: 크기 또는 타입
      }
      case T::AposLBrace: {   // 타입 이름이 붙은 assignment pattern
        if (e->k != EK::Ident && e->k != EK::Scope && e->k != EK::Index && e->k != EK::PartSel) return e;
        Expr* pt = primary(); TypeSpec* ts = new TypeSpec; ts->k = TypeSpec::Named; ts->loc = e->loc; ts->name = e; pt->ty = ts; e = pt; break;
      }
      case T::PlusPlus: case T::MinusMinus: { p++; Expr* x = mk(EK::IncDec, l); x->op = toks[p - 1].k; x->post = true; x->a = {e}; e = x; break; }
      case T::kw_with: {
        if (e->k != EK::Call && e->k != EK::Member && e->k != EK::Ident && e->k != EK::Scope) return e;
        Expr* cal = e->k == EK::Call ? e->a[0] : e;
        bool rnd = cal->name && *cal->name == "randomize";
        if (noWith && !rnd) return e; if (e->with) fatalAt(l, "a method call can have only one 'with' clause");
        if (e->k != EK::Call && (rnd || e->k == EK::Member)) { Expr* c = mk(EK::Call, e->loc); c->a = {e}; e = c; }
        p++;
        if (rnd) {
          if (is(T::LParen)) { p++; e->with = mk(EK::Concat, l); if (!is(T::RParen)) do { Expr* id = mk(EK::Ident, loc()); id->name = ident(); e->with->a.push_back(id); } while (accept(T::Comma)); need(T::RParen); }
          if (is(T::LBrace)) { Item* it = new Item; it->k = IK::Constraint; it->loc = loc(); it->cons = new ConstraintDecl; it->cons->name = nullptr; it->cons->loc = loc(); it->cons->items = constraintBlock(); it->cons->hasBody = true; e->cons = new vector<Item*>{it}; }
        } else if (accept(T::LParen)) { e->with = expr(); need(T::RParen); }
        else if (is(T::LBrack)) { Expr* w = mk(EK::Range, l); p++; w->a = {expr()}; if (accept(T::Colon)) { w->op = T::Colon; w->a.push_back(expr()); } else if (accept(T::PlusColon)) { w->op = T::PlusColon; w->a.push_back(expr()); } else if (accept(T::MinusColon)) { w->op = T::MinusColon; w->a.push_back(expr()); } need(T::RBrack); e->with = w; }
        else unexpected("'(' or '{' after 'with'");
        break;
      }
      default: (void)noParams; return e;
    }
  }
}
void Parser::callArgs(Expr* c) {
  need(T::LParen);
  bool saveLe = noLe, saveArrow = noArrow, saveIdx = noIndex, sw = noWith; noLe = false; noArrow = false; noIndex = false; noWith = false;
  if (!accept(T::RParen)) {
    for (;;) {
      if (is(T::Dot) && at(1).k == T::Ident && at(2).k == T::LParen) {
        p++; Atom n = ident(); p++; c->argNames.resize(c->a.size() - 1); c->argNames.push_back(n); c->a.push_back(is(T::RParen) ? nullptr : exprOrType()); need(T::RParen);
      } else if (is(T::Comma) || is(T::RParen)) { if (!c->argNames.empty()) fatalAt(loc(), "positional argument after named argument"); c->a.push_back(nullptr); }
      else {
        if (!c->argNames.empty()) { fatalAt(loc(), "positional argument after named argument"); }
        if (is(T::kw_posedge) || is(T::kw_negedge) || is(T::kw_edge)) c->a.push_back(eventExpr());   // $past의 클럭 인자 등
        else if (is(T::At)) { SrcLoc l = loc(); Expr* ck = mk(EK::Clocked, l); p++; ck->a = eventList(); c->a.push_back(ck); }
        else c->a.push_back(exprOrType());
      }
      if (accept(T::Comma)) continue;
      need(T::RParen); break;
    }
  }
  if (!c->argNames.empty()) c->argNames.resize(c->a.size() - 1);
  noLe = saveLe; noArrow = saveArrow; noIndex = saveIdx; noWith = sw;
}
Expr* Parser::exprOrType() { 
  if (is(T::kw_virtual)) { Expr* e = mk(EK::TypeRef, loc()); e->ty = dataType(false); return e; }
  // 순서/속성 인스턴스 인자로 오는 시퀀스 식은 지원 범위를 식으로 제한한다
  return minTypMaxE(); }
Expr* Parser::minTypMaxE() {
  Expr* e = expr();
  if (is(T::Colon) && allowMtm) { SrcLoc l = loc(); p++; Expr* t = expr(); need(T::Colon); Expr* m = expr(); Expr* r = mk(EK::MinTypMax, l); r->a = {e, t, m}; return r; }
  return e;
}
Expr* Parser::minTypMax(bool typeOk) {
  if (typeOk && is(T::kw_virtual)) return exprOrType();
  if (typeOk && is(T::Dollar) && (at(1).k == T::RParen || at(1).k == T::Comma)) { p++; return mk(EK::Dollar, loc()); }
  bool s = allowMtm; allowMtm = true; Expr* e = minTypMaxE(); allowMtm = s; return e;
}

Expr* Parser::primary() {
  SrcLoc l = loc(); const Token& t = cur();
  switch (t.k) {
    case T::Number: { Expr* e = mk(EK::Number, l); e->name = t.text; e->aux = t.aux; p++; return e; }
    case T::Real: { Expr* e = mk(EK::Real, l); e->name = t.text; p++; return e; }
    case T::Time: { Expr* e = mk(EK::Time, l); e->name = t.text; e->aux = t.aux; p++; return e; }
    case T::String: { Expr* e = mk(EK::String, l); e->name = t.text; p++; return e; }
    case T::Dollar: p++; return mk(EK::Dollar, l);
    case T::kw_null: p++; return mk(EK::Null, l);
    case T::kw_this: p++; return mk(EK::This, l);
    case T::kw_super: p++; return mk(EK::Super, l);
    case T::kw_default: if (at(1).k == T::Colon || at(1).k == T::RParen) { p++; return mk(EK::Default, l); } unexpected("expression");
    case T::kw_local: if (at(1).k == T::ColonColon) { Expr* e = mk(EK::Ident, l); e->name = intern("local"); p++; return e; } unexpected("expression");
    case T::Ident: {
      Expr* e = mk(EK::Ident, l); e->name = t.text; e->escaped = t.escaped; p++;
      if (is(T::Hash) && at(1).k == T::LParen && !noParam) e->params = new vector<ParamArg>(paramArgs());
      return e;
    }
    case T::SysIdent: {
      Expr* e; string n = *t.text;
      if (n == "$unit" || n == "$root") { e = mk(EK::Ident, l); e->name = t.text; p++; return e; }
      e = mk(EK::SysCall, l); e->name = t.text; p++;
      if (is(T::LParen)) { e->a.push_back(nullptr); callArgs(e); e->a.erase(e->a.begin()); }
      return e;
    }
    case T::LParen: {
      p++; bool sl = noLe, sa = noArrow, si = noIndex, sp = noParam, sw = noWith; noLe = noArrow = noIndex = noParam = noWith = false;
      bool sm = allowMtm; allowMtm = true;
      Expr* e = minTypMaxE(); allowMtm = sm;
      if (isAssignOp(cur().k)) { Expr* x = mk(EK::AssignE, loc()); x->op = cur().k; p++; x->a = {e, expr()}; e = x; }
      need(T::RParen); noLe = sl; noArrow = sa; noIndex = si; noParam = sp; noWith = sw;
      if (e->k == EK::Ident || e->k == EK::Member || e->k == EK::Scope || e->k == EK::Cond || e->k == EK::Binary || e->k == EK::Unary) e->paren = true;
      return e;
    }
    case T::LBrace: {
      p++; bool sl = noLe, sa = noArrow, si = noIndex, sw = noWith; noLe = noArrow = noIndex = noWith = false;
      Expr* r;
      if (is(T::Shl) || is(T::Shr)) {
        r = mk(EK::Stream, l); r->op = cur().k; p++;
        if (!is(T::LBrace)) { if (isTypeKw(cur().k)) r->ty = dataType(false); else r->with = binary(1); }
        need(T::LBrace);
        do { Expr* x = expr(); r->a.push_back(x); } while (accept(T::Comma));
        need(T::RBrace); need(T::RBrace);
      } else if (accept(T::RBrace)) r = mk(EK::Concat, l);
      else {
        Expr* f = expr();
        if (is(T::LBrace)) {
          p++; r = mk(EK::Repl, l); r->a = {f};
          do r->a.push_back(expr()); while (accept(T::Comma));
          need(T::RBrace); need(T::RBrace);
        } else { r = mk(EK::Concat, l); r->a = {f}; while (accept(T::Comma)) r->a.push_back(expr()); need(T::RBrace); }
      }
      noLe = sl; noArrow = sa; noIndex = si; noWith = sw;
      return r;
    }
    case T::AposLBrace: {
      p++; bool sl = noLe, sa = noArrow, si = noIndex, sw = noWith; noLe = noArrow = noIndex = noWith = false;
      Expr* r = mk(EK::Pattern, l);
      if (!accept(T::RBrace)) {
        for (bool first = true;; first = false) {
          Expr* k = nullptr; Expr* v;
          if (is(T::kw_default)) { k = mk(EK::Default, loc()); p++; need(T::Colon); v = expr(); }
          else {
            v = exprOrTypeKey();
            if (first && is(T::LBrace)) {   // '{n{...}}
              p++; r->op = T::Star; r->a = {v}; do r->a.push_back(expr()); while (accept(T::Comma)); need(T::RBrace); need(T::RBrace); break; }
            if (accept(T::Colon)) { k = v; v = expr(); }
          }
          r->a.push_back(k); r->a.push_back(v);
          if (accept(T::Comma)) continue;
          need(T::RBrace); break;
        }
      }
      noLe = sl; noArrow = sa; noIndex = si; noWith = sw;
      return r;
    }
    case T::kw_signed: case T::kw_unsigned: case T::kw_const: {
      if (at(1).k != T::Apos) unexpected("expression");
      Expr* c = mk(EK::Cast, l); c->op = t.k; p += 2; need(T::LParen); c->a = {expr()}; need(T::RParen); return c;
    }
    case T::kw_new: {
      p++; Expr* e = mk(EK::New, l);
      if (is(T::LBrack)) { p++; e->op = T::LBrack; e->a = {expr()}; need(T::RBrack); if (accept(T::LParen)) { e->with = expr(); need(T::RParen); } return e; }
      if (is(T::LParen)) { e->op = T::LParen; e->a.push_back(nullptr); callArgs(e); e->a.erase(e->a.begin()); return e; }
      if (is(T::Ident) || is(T::kw_this)) { e->op = T::kw_new; e->a = {postfix(primary())}; return e; }   // 얕은 복사
      return e;
    }
    case T::kw_tagged: { p++; Expr* e = mk(EK::Tagged, l); e->name = ident(); if (!is(T::Semi) && !is(T::RParen) && !is(T::Comma) && !is(T::RBrace)) e->a = {unary()}; return e; }
    default:
      if (isTypeKw(t.k)) {
        TypeSpec* ts = dataType(false);
        if (is(T::Apos) && at(1).k == T::LParen) { p += 2; Expr* c = mk(EK::Cast, l); c->ty = ts; c->a = {expr()}; need(T::RParen); return c; }
        if (is(T::AposLBrace)) { Expr* e = primary(); e->ty = ts; return e; }
        Expr* e = mk(EK::TypeRef, l); e->ty = ts; return e;
      }
      unexpected("expression");
  }
}
Expr* Parser::exprOrTypeKey() { return expr(); }
bool Parser::isAssignOp(T t) {
  switch (t) {
    case T::Assign: case T::PlusEq: case T::MinusEq: case T::StarEq: case T::SlashEq: case T::PercentEq: case T::AndEq: case T::OrEq: case T::XorEq:
    case T::ShlEq: case T::ShrEq: case T::AShlEq: case T::AShrEq: return true;
    default: return false;
  }
}

// ---------------------------------------------------------------- 지연과 이벤트
Expr* Parser::delayValue() {   // # 다음의 값
  if (accept(T::LParen)) { Expr* e = minTypMax(false); need(T::RParen); return e; }
  SrcLoc l = loc();
  if (is(T::Number) || is(T::Real) || is(T::Time)) return primary();
  if (is(T::Minus) || is(T::Plus)) unexpected("delay value");
  Expr* e;
  if (is(T::kw_this)) { p++; e = mk(EK::This, l); }
  else if (is(T::SysIdent) || is(T::kw_local)) { bool s = noParam; noParam = true; e = primary(); noParam = s; }
  else { e = mk(EK::Ident, l); e->name = ident("delay value"); if (is(T::Hash) && at(1).k == T::LParen && at(skipBal(p + 1) - p).k == T::ColonColon) e->params = new vector<ParamArg>(paramArgs()); }
  while ((is(T::Dot) || is(T::ColonColon) || is(T::LBrack)) && (is(T::LBrack) || at(1).k == T::Ident)) {
    if (is(T::LBrack)) { Expr* m = mk(EK::Index, loc()); p++; m->a = {e, expr()}; need(T::RBrack); e = m; continue; }
    bool sc = is(T::ColonColon); p++; Expr* m = mk(sc ? EK::Scope : EK::Member, l); m->a = {e}; m->name = ident(); e = m; }
  return e;
}
vector<Expr*>* Parser::delay3() {   // #d 또는 #(d1,d2,d3)
  auto* v = new vector<Expr*>; need(T::Hash);
  if (accept(T::LParen)) { do v->push_back(minTypMax(false)); while (accept(T::Comma)); need(T::RParen); }
  else v->push_back(delayValue());
  if (v->size() > 3) errorAt(loc(), "too many delay values");
  return v;
}
Expr* Parser::eventExpr() {
  Expr* e = mk(EK::EdgeE, loc());
  if (is(T::LParen)) {   // 괄호로 묶인 이벤트 식인지 확인
    size_t q = p + 1; while (toks[q].k == T::LParen) q++;
    if (toks[q].k == T::kw_posedge || toks[q].k == T::kw_negedge || toks[q].k == T::kw_edge) {
      p++; vector<Expr*> l = eventList(); 
      if (l.size() == 1) { if (accept(T::kw_iff)) l[0]->a.push_back(expr()); return l[0]; }
      e->a = l; e->op = T::Comma; return e; }
  }
  if (is(T::kw_posedge) || is(T::kw_negedge) || is(T::kw_edge)) { e->op = cur().k; p++; }
  bool s = noWith; e->a = {expr()}; noWith = s;
  if (accept(T::kw_iff)) e->a.push_back(expr());
  return e;
}
vector<Expr*> Parser::eventList() {   // '(' 는 이미 소비됨
  vector<Expr*> v;
  do { Expr* e = eventExpr(); if (e->op == T::Comma) v.insert(v.end(), e->a.begin(), e->a.end()); else v.push_back(e); } while (accept(T::Comma) || accept(T::kw_or));
  need(T::RParen); return v;
}
bool Parser::eventControl(vector<Expr*>& ev) {   // @ 소비 후. @* 이면 true
  if (accept(T::Star) || accept(T::ParenStarParen)) return true;
  if (accept(T::LParen)) {
    if (is(T::Star) && at(1).k == T::RParen) { p += 2; return true; }
    ev = eventList(); return false; }
  Expr* e = mk(EK::EdgeE, loc()); bool s = noParam, w = noWith; noParam = true; noWith = true;
  SrcLoc l = loc(); Expr* x;
  if (is(T::kw_this)) { p++; x = mk(EK::This, l); } else if (is(T::kw_super)) { p++; x = mk(EK::Super, l); }
  else { x = mk(EK::Ident, l); if (is(T::SysIdent)) { x->name = cur().text; p++; } else x->name = ident("event expression"); }
  while (is(T::Dot) || is(T::ColonColon) || is(T::LBrack)) {
    if (is(T::LBrack)) { p++; Expr* m = mk(EK::Index, l); m->a = {x, expr()}; need(T::RBrack); x = m; continue; }
    bool sc = is(T::ColonColon); p++; Expr* m = mk(sc ? EK::Scope : EK::Member, l); m->a = {x}; m->name = ident(); x = m;
  }
  if (is(T::LParen) && 0) {}
  noParam = s; noWith = w; e->a = {x}; ev.push_back(e); return false;
}

// ---------------------------------------------------------------- 문장
Stmt* Parser::mkS(SK k, SrcLoc l) { Stmt* s = new Stmt; s->k = k; s->loc = l; return s; }

bool Parser::isBlockDecl() {
  switch (cur().k) {
    case T::kw_typedef: case T::kw_parameter: case T::kw_localparam: case T::kw_import: case T::kw_automatic: case T::kw_const: case T::kw_var: case T::kw_let: return true;
    case T::kw_static: return true;
    case T::kw_virtual: return true;
    case T::kw_event: case T::kw_nettype: return true;
    case T::kw_void: return false;
    case T::Ident: case T::kw_local: case T::SysIdent: return looksLikeDecl(p);
    default: return isTypeKw(cur().k) && at(1).k != T::Apos;
  }
}
void Parser::blockDecl(vector<VarDecl*>& decls, vector<Item*>& items) {
  switch (cur().k) {
    case T::kw_typedef: items.push_back(typedefDecl()); return;
    case T::kw_parameter: case T::kw_localparam: paramDecl(items); return;
    case T::kw_import: importDecl(items); return;
    case T::kw_let: items.push_back(letDecl()); return;
    default: {
      vector<VarDecl*> v = varDecls(); decls.insert(decls.end(), v.begin(), v.end());
      for (VarDecl* d : v) { Item* it = new Item; it->k = IK::Var; it->loc = d->loc; it->name = d->name; it->var = d; items.push_back(it); }
    }
  }
}
vector<VarDecl*> Parser::varDecls() {   // [const][var][static|automatic] type a, b=...;
  bool cst = false, var = false; int life = 0;
  for (;;) {
    if (accept(T::kw_const)) cst = true; else if (accept(T::kw_var)) var = true;
    else if (accept(T::kw_static)) life = 1; else if (accept(T::kw_automatic)) life = 2; else break;
  }
  TypeSpec* t;
  if (is(T::Ident) && !looksLikeDecl(p)) { if (!var && !cst && !life) unexpected("data type"); t = new TypeSpec; t->loc = loc(); }
  else t = dataType(var || cst || life);
  vector<VarDecl*> r;
  do {
    VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident("variable name"); v->type = t; v->isConst = cst; v->life = life; v->explicitVar = var;
    v->dims = unpackedDims();
    if (accept(T::Assign)) v->init = expr();
    r.push_back(v);
  } while (accept(T::Comma));
  need(T::Semi); return r;
}

Stmt* Parser::block(T close, Stmt* s) {   // begin/fork 다음부터
  if (accept(T::Colon)) { Atom n = ident("block name"); if (s->label) errorAt(loc(), "block has both a label and a name"); s->label = n; }
  bool declOk = true;
  auto closing = [&] { return close == T::kw_end ? is(T::kw_end) : (is(T::kw_join) || is(T::kw_join_any) || is(T::kw_join_none)); };
  while (!closing()) {
    if (is(T::Eof)) unexpected(close == T::kw_end ? "'end'" : "'join'");
    if (isBlockDecl()) { if (!declOk) errorAt(loc(), "declaration must precede statements in a block"); if (!s->label) reqSV(loc(), "a declaration in an unnamed block"); blockDecl(s->decls, s->items); continue; }
    declOk = false; s->body.push_back(stmt());
  }
  s->op = cur().k; p++;
  endLabel(s->label);
  return s;
}
Stmt* Parser::stmtOrNull() { return stmt(); }

Stmt* Parser::stmt() {
  SrcLoc l = loc(); Atom label = nullptr;
  if (is(T::Ident) && at(1).k == T::Colon) { label = ident(); p++; }
  if (label && (is(T::kw_begin) || is(T::kw_fork))) {
    bool fk = is(T::kw_fork); p++; Stmt* b = mkS(fk ? SK::Fork : SK::Block, l); b->label = label; return block(fk ? T::kw_join : T::kw_end, b); }
  Stmt* s = stmt1();
  if (label) {
    if (s->k == SK::Assert || s->k == SK::Assume || s->k == SK::Cover) { Stmt* b = mkS(SK::Block, l); b->label = label; b->body = {s}; return b; }   // 레이블은 이름 있는 블록을 만든다 (16.3)
    if (s->k == SK::ConcurrentAssert) { s->label = label; if (s->item) s->item->name = label; }
    else if (s->k == SK::For || s->k == SK::Foreach || s->k == SK::While || s->k == SK::Repeat || s->k == SK::Forever || s->k == SK::DoWhile || s->k == SK::If || s->k == SK::Case) { Stmt* b = mkS(SK::Block, l); b->label = label; b->body = {s}; b->op = T::kw_end; s->inLabel = true; s = b; }
    else s->label = label;
  }
  return s;
}
Expr* Parser::lvalue() {
  bool a = noLe; noLe = true; Expr* e;
  if (is(T::PlusPlus) || is(T::MinusMinus)) e = unary(); else e = postfix(primary());
  noLe = a; return e;
}
Stmt* Parser::assignOrCall(bool allowNb) {   // 세미콜론은 부르는 쪽에서 처리
  SrcLoc l = loc(); Expr* e = lvalue();
  if (isAssignOp(cur().k)) {
    Stmt* s = mkS(SK::Assign, l); s->op = cur().k; p++; s->e = e;
    if (s->op == T::Assign) intraDelay(s);
    s->e2 = expr(); return s;
  }
  if (is(T::Le) && allowNb) { p++; Stmt* s = mkS(SK::NbAssign, l); s->e = e; intraDelay(s); s->e2 = expr(); return s; }
  Stmt* s = mkS(SK::Expr, l); s->e = e;
  if (e->k != EK::Call && e->k != EK::SysCall && e->k != EK::IncDec && e->k != EK::Cast && e->k != EK::Ident && e->k != EK::Member && e->k != EK::Scope) fatalAt(l, "syntax error: expression is not a statement");
  if (e->paren) fatalAt(l, "syntax error: expression is not a statement");
  if (e->k == EK::Cast && !(e->ty && e->ty->kw == T::kw_void)) fatalAt(l, "syntax error: only void casts may be used as a statement");
  return s;
}
void Parser::intraDelay(Stmt* s) {
  if (is(T::kw_repeat)) { p++; need(T::LParen); s->e3 = expr(); need(T::RParen); s->repeatCtl = true; need(T::At); s->s2 = mkS(SK::EventCtl, loc()); if (eventControl(s->s2->list)) errorAt(loc(), "@* is not allowed here"); return; }
  if (is(T::Hash)) { p++; s->e3 = delayValue(); s->s2 = mkS(SK::Delay, loc()); return; }
  if (is(T::At)) { p++; s->s2 = mkS(SK::EventCtl, loc()); if (eventControl(s->s2->list)) errorAt(loc(), "@* is not allowed here"); return; }
  if (is(T::HashHash)) { p++; s->s2 = mkS(SK::CycleDelay, loc()); s->e3 = delayValue(); }
}
void Parser::actionBlock(Stmt*& pass, Stmt*& fail) {
  if (is(T::kw_else)) { p++; fail = stmt(); return; }
  pass = stmt(); if (accept(T::kw_else)) fail = stmt();
}

Stmt* Parser::stmt1() {
  SrcLoc l = loc(); T t = cur().k;
  switch (t) {
    case T::Semi: p++; return mkS(SK::Null, l);
    case T::kw_begin: p++; return block(T::kw_end, mkS(SK::Block, l));
    case T::kw_fork: p++; return block(T::kw_join, mkS(SK::Fork, l));
    case T::kw_unique: case T::kw_unique0: case T::kw_priority: {
      p++; Stmt* s; if (!is(T::kw_if) && !is(T::kw_case) && !is(T::kw_casex) && !is(T::kw_casez)) unexpected("'if' or 'case'"); s = stmt1(); s->qual = t; return s; }
    case T::kw_if: {
      p++; Stmt* s = mkS(SK::If, l); need(T::LParen); s->e = expr(); need(T::RParen); s->s1 = stmtOrNull(); if (accept(T::kw_else)) s->s2 = stmtOrNull(); return s; }
    case T::kw_case: case T::kw_casex: case T::kw_casez: {
      p++; Stmt* s = mkS(SK::Case, l); s->op = t; need(T::LParen); s->e = expr(); need(T::RParen);
      if (accept(T::kw_inside)) s->inside = true; else if (accept(T::kw_matches)) s->matches = true;
      bool def = false;
      while (!is(T::kw_endcase)) {
        CaseItem ci; 
        if (accept(T::kw_default)) { accept(T::Colon); ci.isDefault = true; if (def) errorAt(loc(), "multiple default items in case"); def = true; }
        else {
          do { if (s->matches) { Expr* pt = pattern(); if (accept(T::AndAndAnd)) { Expr* e = mk(EK::Binary, l); e->op = T::AndAndAnd; e->a = {pt, expr()}; pt = e; } ci.labels.push_back(pt); } else ci.labels.push_back(s->inside ? rangeOrExpr() : expr()); } while (accept(T::Comma));
          need(T::Colon);
        }
        ci.body = stmtOrNull(); s->cases.push_back(ci);
      }
      if (s->cases.empty()) errorAt(l, "case statement has no items");
      p++; return s;
    }
    case T::kw_randcase: {
      p++; Stmt* s = mkS(SK::RandCase, l);
      while (!is(T::kw_endcase)) { CaseItem ci; ci.labels = {expr()}; need(T::Colon); ci.body = stmtOrNull(); s->cases.push_back(ci); }
      p++; return s;
    }
    case T::kw_randsequence: return randSequence();
    case T::kw_for: {
      p++; Stmt* s = mkS(SK::For, l); need(T::LParen);
      if (is(T::Semi) && opt.gen < 2012) errorAt(loc(), "a for loop without an initialization needs IEEE 1800-2012");
      if (!is(T::Semi)) {
        if (isBlockDecl()) {
          accept(T::kw_var); TypeSpec* ty = nullptr;
          do {
            if (!ty || isTypeKw(cur().k) || looksLikeDecl(p) || is(T::kw_var)) { accept(T::kw_var); ty = dataType(false); }
            VarDecl* v = new VarDecl; v->loc = loc(); v->name = ident(); v->type = ty; v->dims = unpackedDims(); need(T::Assign); v->init = expr(); v->life = 2; s->decls.push_back(v);
          } while (accept(T::Comma));
        } else do s->body.push_back(assignOrCall(false)); while (accept(T::Comma));
      }
      need(T::Semi); if (!is(T::Semi)) s->e = expr(); else if (opt.gen < 2012) errorAt(loc(), "a for loop without a condition needs IEEE 1800-2012"); need(T::Semi); if (is(T::RParen) && opt.gen < 2012) errorAt(loc(), "a for loop without a step needs IEEE 1800-2012");
      Stmt* st = mkS(SK::Block, l);
      if (!is(T::RParen)) do st->body.push_back(assignOrCall(false)); while (accept(T::Comma));
      s->s2 = st; need(T::RParen); s->s1 = stmtOrNull(); return s;
    }
    case T::kw_while: { p++; Stmt* s = mkS(SK::While, l); need(T::LParen); s->e = expr(); need(T::RParen); s->s1 = stmtOrNull(); return s; }
    case T::kw_do: { p++; Stmt* s = mkS(SK::DoWhile, l); s->s1 = stmtOrNull(); need(T::kw_while); need(T::LParen); s->e = expr(); need(T::RParen); need(T::Semi); return s; }
    case T::kw_repeat: { p++; Stmt* s = mkS(SK::Repeat, l); need(T::LParen); s->e = expr(); need(T::RParen); s->s1 = stmtOrNull(); return s; }
    case T::kw_forever: { p++; Stmt* s = mkS(SK::Forever, l); s->s1 = stmtOrNull(); return s; }
    case T::kw_foreach: {
      p++; Stmt* s = mkS(SK::Foreach, l); need(T::LParen); s->e = foreachHead(s->list); need(T::RParen); s->s1 = stmtOrNull(); return s; }
    case T::kw_break: p++; need(T::Semi); return mkS(SK::Break, l);
    case T::kw_continue: p++; need(T::Semi); return mkS(SK::Continue, l);
    case T::kw_return: { p++; Stmt* s = mkS(SK::Return, l); if (!is(T::Semi)) s->e = expr(); need(T::Semi); return s; }
    case T::Hash: { p++; Stmt* s = mkS(SK::Delay, l); s->e = delayValue(); s->s1 = stmtOrNull(); return s; }
    case T::HashHash: { p++; Stmt* s = mkS(SK::CycleDelay, l); s->e = delayValue(); s->s1 = stmtOrNull(); return s; }
    case T::At: { p++; Stmt* s = mkS(SK::EventCtl, l); eventControl(s->list); s->s1 = stmtOrNull(); return s; }
    case T::kw_wait: {
      p++;
      if (accept(T::kw_fork)) { need(T::Semi); return mkS(SK::WaitFork, l); }
      Stmt* s = mkS(SK::Wait, l); need(T::LParen); s->e = expr(); need(T::RParen); s->s1 = stmtOrNull(); return s;
    }
    case T::kw_wait_order: { p++; Stmt* s = mkS(SK::WaitOrder, l); need(T::LParen); do s->list.push_back(expr()); while (accept(T::Comma)); need(T::RParen); actionBlock(s->s1, s->s2); return s; }
    case T::kw_disable: {
      p++; if (accept(T::kw_fork)) { need(T::Semi); return mkS(SK::DisableFork, l); }
      Stmt* s = mkS(SK::Disable, l); s->e = expr(); need(T::Semi); return s;
    }
    case T::Arrow: case T::ArrowArrow: {
      p++; Stmt* s = mkS(t == T::Arrow ? SK::Trigger : SK::NbTrigger, l);
      if (t == T::ArrowArrow) intraDelay(s);
      s->e = postfix(primary()); need(T::Semi); return s;
    }
    case T::kw_assign: case T::kw_force: { p++; Stmt* s = mkS(t == T::kw_assign ? SK::ProcAssign : SK::Force, l); s->e = lvalue(); need(T::Assign); s->e2 = expr(); need(T::Semi); return s; }
    case T::kw_deassign: case T::kw_release: { p++; Stmt* s = mkS(t == T::kw_deassign ? SK::Deassign : SK::Release, l); s->e = lvalue(); need(T::Semi); return s; }
    case T::kw_assert: case T::kw_assume: case T::kw_cover: case T::kw_restrict: {
      if (at(1).k == T::kw_property || at(1).k == T::kw_sequence) { Stmt* s = mkS(SK::ConcurrentAssert, l); s->item = concurrentAssert(); return s; }
      p++; Stmt* s = mkS(t == T::kw_assert ? SK::Assert : t == T::kw_assume ? SK::Assume : SK::Cover, l);
      if (is(T::Hash)) { p++; if (!is(T::Number) || *cur().text != "0") unexpected("'0'"); p++; s->deferred = true; }
      else if (accept(T::kw_final)) s->deferred = s->final_ = true;
      need(T::LParen); s->e = expr(); need(T::RParen);
      if (t == T::kw_cover) s->s1 = stmt(); else actionBlock(s->s1, s->s2);
      return s;
    }
    case T::kw_expect: { p++; Stmt* s = mkS(SK::Expect, l); Item* it = new Item; it->k = IK::Assert; it->loc = l; it->kw = T::kw_expect; need(T::LParen); it->pexpr = propertySpec(); need(T::RParen); actionBlock(it->pass, it->fail); s->item = it; return s; }
    default: break;
  }
  Stmt* s = assignOrCall(true); need(T::Semi); return s;
}
Expr* Parser::foreachHead(vector<Expr*>& vars) {
  SrcLoc l = loc(); Expr* e;
  if (is(T::kw_this)) { p++; e = mk(EK::This, l); } else if (is(T::kw_super)) { p++; e = mk(EK::Super, l); }
  else { e = mk(EK::Ident, l); if (is(T::kw_local)) { p++; e->name = intern("local"); } else e->name = ident("array name"); if (is(T::Hash) && at(1).k == T::LParen) e->params = new vector<ParamArg>(paramArgs()); }
  for (;;) {
    if (is(T::Dot) || is(T::ColonColon)) { bool sc = is(T::ColonColon); p++; Expr* m = mk(sc ? EK::Scope : EK::Member, l); m->a = {e}; m->name = ident(); e = m; continue; }
    if (is(T::LParen)) { Expr* c = mk(EK::Call, l); c->a = {e}; callArgs(c); e = c; continue; }
    if (!is(T::LBrack)) unexpected("'['");
    if (toks[skipBal(p)].k == T::RParen) break;
    p++; Expr* x = mk(EK::Index, l); x->a = {e, expr()}; need(T::RBrack); e = x;
  }
  p++;
  for (;;) {
    if (is(T::Comma)) { vars.push_back(nullptr); p++; if (is(T::RBrack)) vars.push_back(nullptr); else continue; }
    if (accept(T::RBrack)) break;
    Expr* v = mk(EK::Ident, loc()); v->name = ident("loop variable"); vars.push_back(v);
    if (accept(T::RBrack)) break;
    need(T::Comma); if (is(T::RBrack)) { vars.push_back(nullptr); p++; break; }
  }
  return e;
}

Stmt* Parser::randSequence() {
  SrcLoc l = loc(); p++; Stmt* s = mkS(SK::RandSequence, l); auto* rs = new RandSeq; s->aux = rs;
  need(T::LParen); if (!is(T::RParen)) rs->top = ident(); need(T::RParen);
  std::function<RsProd*()> prod = [&]() -> RsProd* {
    RsProd* r = new RsProd; r->loc = loc();
    auto item = [&]() -> RsProd* { RsProd* q = new RsProd; q->loc = loc(); q->k = RsProd::Name; q->name = ident("production name"); if (is(T::LParen)) { q->call = mk(EK::Call, loc()); q->call->a = {nullptr}; callArgs(q->call); } return q; };
    if (is(T::LBrace)) { r->k = RsProd::Code; r->code = rsCode(); return r; }
    if (accept(T::kw_if)) { r->k = RsProd::If; need(T::LParen); r->e = expr(); need(T::RParen); r->sub.push_back(item()); if (accept(T::kw_else)) r->sub.push_back(item()); return r; }
    if (accept(T::kw_repeat)) { r->k = RsProd::Repeat; need(T::LParen); r->e = expr(); need(T::RParen); r->sub.push_back(item()); return r; }
    if (accept(T::kw_case)) {
      r->k = RsProd::Case; need(T::LParen); r->e = expr(); need(T::RParen);
      while (!accept(T::kw_endcase)) { vector<Expr*> lab; if (accept(T::kw_default)) accept(T::Colon); else { do lab.push_back(expr()); while (accept(T::Comma)); need(T::Colon); } r->labels.push_back(lab); r->sub.push_back(item()); need(T::Semi); }
      return r;
    }
    return item();
  };
  while (!accept(T::kw_endsequence)) {
    RsProduction pr; pr.loc = loc();
    if (isTypeKw(cur().k) || (is(T::Ident) && at(1).k == T::Ident)) pr.ret = dataType(false);
    pr.name = ident("production name");
    if (is(T::LParen)) pr.ports = tfPorts();
    need(T::Colon);
    do {
      RsRule r;
      if (is(T::kw_rand) && at(1).k == T::kw_join) { p += 2; r.randJoin = true; if (accept(T::LParen)) { r.joinExpr = expr(); need(T::RParen); } }
      while (!is(T::Or) && !is(T::Semi) && !is(T::ColonEq)) r.prods.push_back(prod());
      if (accept(T::ColonEq)) { r.weight = is(T::LParen) ? postfix(primary()) : primary(); if (is(T::LBrace)) r.code = rsCode(); }
      pr.rules.push_back(r);
    } while (accept(T::Or));
    need(T::Semi); rs->prods.push_back(pr);
  }
  return s;
}
Stmt* Parser::rsCode() {
  Stmt* b = mkS(SK::Block, loc()); need(T::LBrace); b->op = T::kw_end;
  while (!is(T::RBrace)) { if (isBlockDecl()) blockDecl(b->decls, b->items); else b->body.push_back(stmt()); }
  p++; return b;
}
