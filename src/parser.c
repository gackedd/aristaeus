/* ---------- parser ---------- */
typedef struct Node Node;
typedef struct Sym { char *name; Type *type; int mut, id, global, depth, live; struct Sym *next; } Sym;
struct Node { int user; int op, line; char *s; Node *a, *b, *c, *d, *next; Type *type, *decl; Sym *sym; int fn; };
enum { E_INT=1, E_FLOAT, E_STR, E_BOOL, E_NAME, E_LIST, E_INDEX, E_CALL, E_UN, E_BIN, E_FIELD, E_MAP, E_ENUM, E_LAMBDA, E_FNREF, E_TUPLE, E_PICK, S_TRY, S_MATCH, S_CASE,
       S_LET, S_ASSIGN, S_IF, S_WHILE, S_FOR, S_EACH, S_RETURN, S_BREAK, S_CONTINUE, S_CHECK, S_EXPR };
static Node *node(int op, int line) { Node *n = mem(sizeof *n); n->op = op; n->line = line; return n; }
#define PEEK (toks[pos].s)
#define LINE (toks[pos].line)
static int is(const char *s) { return toks[pos].kind != T_STR && !strcmp(PEEK, s); }
static int eat(const char *s) { if (is(s)) { pos++; return 1; } return 0; }
static void need(const char *s) { if (!eat(s)) die(LINE, "expected '%s' but found '%s'", s, PEEK); }
static int reserved(const char *s) {
  static const char *w[] = {"fn","end","if","then","elseif","else","while","for","in","do","let","var","return","break",
    "continue","check","and","or","not","true","false","int","float","bool","string","struct","enum","match","case","try","catch","import",0};
  for (int i = 0; w[i]; i++) if (!strcmp(s, w[i])) return 1;
  return 0;
}
static int builtin(const char *s) {
  static const char *w[] = {"abs","min","max","clamp","sort","reverse","has","keys","remove","read_file","write_file","append_file",
    "file_exists","insert","remove_at","slice","contains","get","run","run_bytes","print","len","push","pop","str","to_int","to_float","read_line","sqrt",0};
  for (int i = 0; w[i]; i++) if (!strcmp(s, w[i])) return 1;
  return findnative(s) >= 0;
}
static char *ident(void) {
  if (toks[pos].kind != T_NAME || reserved(PEEK)) die(LINE, "expected a new name but found '%s' (it may be reserved)", PEEK);
  return toks[pos++].s;
}
static Type *instantiate(int g, Type **args);
static char *tpn[4]; static Type *tpt[4]; static int ntparams;   /* type names in scope inside <T> */
static int half, nest;   /* half: one '>' of a '>>' already used */
#define DEEPER() do { if (++nest > 400) die(LINE, "code is nested too deeply"); } while (0)
static Type *ptype(void);
static void close_angle(void) {
  if (is(">>")) { if (half) { half = 0; pos++; } else half = 1; return; }
  need(">"); }
static Type *ptype(void) {
  for (int i = 0; i < ntparams; i++) if (eat(tpn[i])) return tpt[i];
  if (eat("fn")) { Type *a[16], *r = &tv; int n = 0; need("(");
    while (!eat(")")) { if (n >= 16) die(LINE, "too many parameters"); a[n++] = ptype(); if (!is(")")) need(","); }
    if (eat("->")) r = ptype(); return fntype(n, a, r); }
  if (eat("{")) { Type *k = ptype(); if (k->k != STR && k->k != INT) die(LINE, "map keys must be string or int"); need(":"); Type *v = ptype(); need("}"); return mapof(k, v); }
  if (eat("(")) { Type *e[8]; int n = 0; do { if (n >= 8) die(LINE, "too many values"); e[n++] = ptype(); } while (eat(",")); need(")");
    return n == 1 ? e[0] : tupletype(n, e); }
  if (eat("[")) { Type *e = ptype(); need("]"); return listof(e); }
  if (eat("int")) return &ti;
  if (eat("float")) return &tf;
  if (eat("bool")) return &tb;
  if (eat("string")) return &ts;
  Type *u = findstruct(PEEK); if (u) { pos++; return u; }
  int g = findgen(PEEK);
  if (g >= 0) { pos++; need("<"); Type *a[4]; int n = 0; DEEPER(); do { if (n >= gens[g].ntp) die(LINE, "too many type arguments"); a[n++] = ptype(); } while (eat(",")); close_angle(); nest--;
    if (n != gens[g].ntp) die(LINE, "%s needs %d type argument(s)", gens[g].name, gens[g].ntp); return instantiate(g, a); }
  die(LINE, "unknown type '%s'", PEEK); return 0;
}
#define MAXL 8192
typedef struct { int n, line, at; char *pn[16]; Type *pt[16], *ret; Node *body, *ref; } Lambda;
static Lambda lambdas[MAXL]; static int nlambda, nglobals_seen;
static Node *block(void);
static void struct_body(Type *u) {
  int line = LINE;
  while (!eat("end")) { char *name = ident(); need(":");
    for (int i = 0; i < u->nf; i++) if (!strcmp(u->field[i], name)) die(LINE, "field '%s' is repeated", name);
    if (u->nf >= 128) die(LINE, "too many fields"); u->field[u->nf] = name; u->ft[u->nf++] = ptype(); eat(","); }
  if (!u->nf) die(line, "a struct needs at least one field"); }
static void enum_body(Type *u) {
  int line = LINE;
  while (!eat("end")) { char *name = ident(); int v = u->nf;
    for (int i = 0; i < v; i++) if (!strcmp(u->field[i], name)) die(LINE, "'%s' is repeated", name);
    if (v >= 128) die(LINE, "too many values"); u->field[u->nf++] = name;
    if (eat("(")) { u->vt[v] = mem(8 * sizeof(Type*)); do { if (u->vn[v] >= 8) die(LINE, "too many values in one case"); u->vt[v][u->vn[v]++] = ptype(); } while (eat(",")); need(")"); }
    eat(","); }
  if (!u->nf) die(line, "an enum needs at least one value"); }
static Type *newtype(int kind, char *name, int boxed) {
  if (nstruct >= MAXS) die(LINE, "too many types");
  Type *u = mem(sizeof *u); u->k = kind; u->name = name; u->sid = nstruct; u->boxed = boxed;
  u->cname = mem(32); snprintf(u->cname, 32, "struct S%d*", nstruct); return structs[nstruct++] = u; }
/* one real type for each set of type arguments, made by reading the declaration again */
static Type *instantiate(int g, Type **args) {
  Gen *d = &gens[g];
  for (int i = 0; i < nstruct; i++) if (structs[i]->base == g + 1 && !memcmp(structs[i]->targs, args, d->ntp * sizeof *args)) return structs[i];
  Buf name = {0}; out(&name, "%s<", d->name); for (int i = 0; i < d->ntp; i++) out(&name, "%s%s", i ? ", " : "", tname(args[i])); out(&name, ">");
  Type *u = newtype(d->kind, name.s, d->boxed); u->base = g + 1; u->ntargs = d->ntp; memcpy(u->targs, args, d->ntp * sizeof *args);
  char *on[4]; Type *ot[4]; int n = ntparams, at = pos, h = half; memcpy(on, tpn, sizeof on); memcpy(ot, tpt, sizeof ot);
  for (int i = 0; i < d->ntp; i++) { tpn[i] = d->tp[i]; tpt[i] = args[i]; } ntparams = d->ntp; pos = d->body; half = 0;
  DEEPER(); if (d->kind == STRUCT) struct_body(u); else enum_body(u); nest--;
  memcpy(tpn, on, sizeof on); memcpy(tpt, ot, sizeof ot); ntparams = n; pos = at; half = h; return u; }
static Type *template_of(int g) {   /* the declaration with its own type names left open */
  Type *p[4]; for (int i = 0; i < gens[g].ntp; i++) { static Type *made[MAXGEN][4];
    if (!made[g][i]) { made[g][i] = mem(sizeof(Type)); made[g][i]->k = PARAM; made[g][i]->name = gens[g].tp[i]; made[g][i]->sid = i; }
    p[i] = made[g][i]; }
  return instantiate(g, p); }
static Node *expr(int level);
static Node *exprlist(const char *close) {
  Node head = {0}, *t = &head;
  if (eat(close)) return 0;
  do { if (is(close)) break; t = t->next = expr(1); } while (eat(","));
  need(close); return head.next;
}
static int prec(void) {
  static const struct { const char *s; int p; } ops[] = {{"or",1},{"and",2},{"==",3},{"~=",3},{"<",3},{">",3},{"<=",3},{">=",3},
    {"|",4},{"~",5},{"&",6},{"<<",7},{">>",7},{"..",8},{"+",9},{"-",9},{"*",10},{"/",10},{"//",10},{"%",10},{"^",12}};
  for (int i = 0; i < 21; i++) if (is(ops[i].s)) return ops[i].p;
  return 0;
}
static Node *primary(void) {
  Tok t = toks[pos]; Node *n;
  if (t.kind==T_INT || t.kind==T_FLOAT || t.kind==T_STR) { pos++; n = node(t.kind==T_INT?E_INT:t.kind==T_FLOAT?E_FLOAT:E_STR, t.line); n->s = t.s; }
  else if (eat("true") || eat("false")) { n = node(E_BOOL, t.line); n->s = t.s; }
  else if (eat("(")) { n = expr(1); need(")"); }
  else if (eat("fn")) {   /* anonymous function */
    if (nlambda >= MAXL) die(t.line, "too many anonymous functions");
    int id = nlambda++; Lambda *f = &lambdas[id]; f->line = t.line; f->ret = &tv; f->at = nglobals_seen; need("(");
    while (!eat(")")) { if (f->n >= 16) die(LINE, "too many parameters"); f->pn[f->n] = ident(); need(":"); f->pt[f->n++] = ptype(); if (!is(")")) need(","); }
    if (eat("->")) f->ret = ptype(); f->body = block(); need("end");
    n = node(E_LAMBDA, t.line); n->fn = id; f->ref = n; }
  else if (t.kind == T_NAME && !strcmp(toks[pos+1].s, ".") && ((findstruct(t.s) && findstruct(t.s)->k == ENUM) || (findgen(t.s) >= 0 && gens[findgen(t.s)].kind == ENUM))) {
    pos += 2; n = node(E_ENUM, t.line); n->decl = findstruct(t.s); n->d = node(0, t.line); n->d->s = t.s; n->s = toks[pos++].s;
    if (is("(") && toks[pos].line == toks[pos-1].line) { pos++; n->user = 1; n->a = exprlist(")"); } }
  else if (eat("[")) { n = node(E_LIST, t.line); n->a = exprlist("]"); }
  else if (eat("{")) { n = node(E_MAP, t.line); Node h = {0}, *q = &h;
    while (!eat("}")) { q = q->next = expr(1); need(":"); q = q->next = expr(1); if (!is("}")) need(","); }
    n->a = h.next; }
  else if (eat("-") || eat("not") || eat("~")) { n = node(E_UN, t.line); n->s = t.s; n->a = expr(strcmp(t.s,"not") ? 11 : 3); }
  else if (t.kind == T_NAME) { pos++; n = node(E_NAME, t.line); n->s = t.s;
    if (eat("(")) { n->op = E_CALL; n->a = exprlist(")"); } }
  else { die(t.line, "expected a value but found '%s'", t.s); return 0; }
  /* indexing must start on the same line as the value */
  while ((is("[") && toks[pos].line == toks[pos-1].line) || is(".")) {
    if (eat(".")) {   /* x.name is a field; x.name(a) means name(x, a) */
      if (toks[pos].kind != T_NAME) die(LINE, "expected a name after '.'");
      if (!strcmp(toks[pos+1].s, "(") && toks[pos+1].line == LINE) { Node *c = node(E_CALL, LINE); c->s = toks[pos].s; pos += 2; n->next = exprlist(")"); c->a = n; n = c; }
      else { Node *f = node(E_FIELD, LINE); f->a = n; f->s = ident(); n = f; }
      continue; }
    pos++; Node *i = node(E_INDEX, t.line); i->a = n; i->b = expr(1); need("]"); n = i; }
  return n;
}
static Node *expr(int level) {
  DEEPER(); Node *left = primary(); int p;
  while ((p = prec()) >= level && p) {
    Node *n = node(E_BIN, LINE); n->s = toks[pos++].s; n->a = left;
    n->b = expr(!strcmp(n->s, "..") || !strcmp(n->s, "^") ? p : p + 1); left = n;
  }
  nest--; return left;
}
static Node *stmt(void);
static Node *block(void) {
  Node head = {0}, *t = &head;
  while (!is("end") && !is("else") && !is("elseif") && !is("case") && !is("catch")) { if (toks[pos].kind == T_EOF) die(LINE, "missing 'end'"); t = t->next = stmt(); while (t->next) t = t->next; }
  return head.next;
}
static Node *ifrest(int line) {
  Node *n = node(S_IF, line); n->a = expr(1); need("then"); n->b = block();
  if (is("elseif")) { int l = LINE; pos++; n->c = ifrest(l); return n; }
  if (eat("else")) n->c = block();
  need("end"); return n;
}
static Node *stmt_inner(void);
static Node *stmt(void) { DEEPER(); Node *n = stmt_inner(); nest--; return n; }
static Node *stmt_inner(void) {
  int line = LINE; Node *n;
  if (is("let") || is("var")) { n = node(S_LET, line); n->fn = is("var"); pos++; n->s = ident();
    if (is(",")) {   /* let a, b = f()  becomes a hidden value and one let per name */
      static int hidden; char *names[8] = {n->s}; int k = 1;
      while (eat(",")) { if (k >= 8) die(line, "too many names"); names[k++] = ident(); } need("=");
      Buf h = {0}; out(&h, "$t%d", ++hidden); n->s = h.s; n->a = expr(1); n->d = node(0, line); n->d->fn = k; Node *q = n;
      for (int i = 0; i < k; i++) { Node *l = node(S_LET, line), *g = node(E_PICK, line), *r = node(E_NAME, line);
        r->s = h.s; g->a = r; g->fn = i; l->a = g; l->s = names[i]; l->fn = n->fn; q = q->next = l; }
      return n; }
    if (eat(":")) n->decl = ptype(); need("="); n->a = expr(1); return n; }
  if (eat("if")) return ifrest(line);
  if (eat("try")) { n = node(S_TRY, line); n->b = block(); need("catch"); n->s = ident(); n->c = block(); need("end"); return n; }
  if (eat("match")) { n = node(S_MATCH, line); n->a = expr(1); Node h = {0}, *q = &h;
    while (eat("case")) { Node *c = node(S_CASE, LINE), vh = {0}, *v = &vh;
      do v = v->next = expr(1); while (eat(",")); c->a = vh.next; need("then"); c->b = block(); q = q->next = c; }
    n->b = h.next; if (eat("else")) { n->fn = 1; n->c = block(); } need("end"); return n; }
  if (eat("while")) { n = node(S_WHILE, line); n->a = expr(1); need("do"); n->b = block(); need("end"); return n; }
  if (eat("for")) {
    char *name = ident(), *second = eat(",") ? ident() : 0;
    if (second) { need("in"); n = node(S_EACH, line); n->a = expr(1); n->c = node(E_NAME, line); n->c->s = second; }
    else if (eat("in")) { n = node(S_EACH, line); n->a = expr(1); }
    else { n = node(S_FOR, line); need("="); n->a = expr(1); need(","); n->c = expr(1); if (eat(",")) n->d = expr(1); }
    n->s = name; need("do"); n->b = block(); need("end"); return n;
  }
  if (eat("return")) { n = node(S_RETURN, line);
    if (toks[pos].line == line && !is("end") && !is("else") && !is("elseif") && !is("catch") && !is("case")) { n->a = expr(1);
      if (is(",")) { Node *t = node(E_TUPLE, line), *q = n->a; t->a = q; while (eat(",")) q = q->next = expr(1); n->a = t; } } return n; }
  if (eat("break")) return node(S_BREAK, line);
  if (eat("continue")) return node(S_CONTINUE, line);
  if (eat("check")) { n = node(S_CHECK, line); n->a = expr(1); return n; }
  if (is("fn")) die(line, "functions can only be declared at the top level");
  Node *e = expr(1);
  if (eat("=")) { if (e->op != E_NAME && e->op != E_INDEX && e->op != E_FIELD) die(line, "can't assign to this");
    n = node(S_ASSIGN, line); n->a = e; n->b = expr(1); return n; }
  { static const char *ops[] = {"+=","-=","*=","/=","..="}, *bin[] = {"+","-","*","/",".."};
    for (int i = 0; i < 5; i++) if (eat(ops[i])) {
      for (Node *x = e; x->op != E_NAME; x = x->a) if (!(x->op == E_FIELD || (x->op == E_INDEX && (x->b->op == E_NAME || x->b->op == E_INT || x->b->op == E_STR))))
        die(line, "%s needs a variable, field or simple index on the left", ops[i]);
      n = node(S_ASSIGN, line); n->a = e; n->b = node(E_BIN, line); n->b->s = (char*)bin[i]; n->b->a = e; n->b->b = expr(1); return n; } }
  if (e->op != E_CALL) die(line, "this line does nothing (only calls can stand alone)");
  n = node(S_EXPR, line); n->a = e; return n;
}

