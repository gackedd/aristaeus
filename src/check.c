/* ---------- semantic analysis ---------- */
#define MAXF 8192
#define MAXG 4096
#define GW (MAXG / 64)   /* words in a set of globals */
typedef struct { char *name; int line, n; char *pn[16]; Type *pt[16], *ret; Node *body; Sym *params[16];
  uint64_t uses[GW]; int *calls, ncalls, capcalls; int ntp, at, origin; Type *tp[4], *bind[4]; int lambda, checked, asvalue, ncap; Sym **caps; } Fn;
static Fn fns[MAXF]; static int nfn, nglobal, nsym, depth, loops, cur = -1;
static Sym *scope;
typedef struct Site { int fn, ready, line; struct Site *next; } Site; static Site *sites;

static Sym *lookup(const char *s) { for (Sym *y = scope; y; y = y->next) if (!strcmp(y->name, s)) return y; return 0; }
typedef struct Frame { int fn, base; struct Frame *up; } Frame;   /* the anonymous functions being checked */
static Frame *frame;
static void capture(Sym *y) {
  for (Frame *f = frame; f; f = f->up) if (!y->global && y->depth < f->base) {
    Fn *fn = &fns[f->fn]; int i = 0; while (i < fn->ncap && fn->caps[i] != y) i++;
    if (i == fn->ncap) { fn->caps = realloc(fn->caps, (fn->ncap + 1) * sizeof *fn->caps); if (!fn->caps) die(0, "out of memory"); fn->caps[fn->ncap++] = y; } }
}
static int findfn(const char *s) { for (int i = 0; i < nfn; i++) if (!strcmp(fns[i].name, s)) return i; return -1; }
static Sym *declare(char *name, Type *t, int mut, int line) {
  Sym *old = lookup(name);
  if (old && old->depth == depth) die(line, "'%s' is already declared in this scope", name);
  if (cur < 0 && depth == 0 && (findfn(name) >= 0 || findstruct(name))) die(line, "'%s' is already a function or struct", name);
  Sym *y = mem(sizeof *y); y->name = name; y->type = t; y->mut = mut; y->id = ++nsym; y->depth = depth;
  y->global = cur < 0 && depth == 0; if (y->global) { if (nglobal >= MAXG) die(line, "too many globals"); y->id = nglobal++; }
  y->next = scope; scope = y; return y;
}
static Type *check(Node *e, Type *want);
static void expect(Node *e, Type *want, const char *what) {
  Type *t = check(e, want);
  if (t != want && !(want == &tf && t == &ti)) die(e->line, "%s must be %s, but got %s", what, tname(want), tname(t));
}
static int num(Type *t) { return t == &ti || t == &tf; }
static int nargs(Node *a) { int n = 0; for (; a; a = a->next) n++; return n; }
static void uses_global(int g) { if (cur >= 0) fns[cur].uses[g / 64] |= (uint64_t)1 << (g % 64); }
static void reaches(int i, int line) {   /* function i may run from here */
  if (cur >= 0) { Fn *f = &fns[cur]; if (f->ncalls && f->calls[f->ncalls-1] == i) return;
    if (f->ncalls == f->capcalls) { f->capcalls = f->capcalls * 2 + 8; f->calls = realloc(f->calls, f->capcalls * sizeof(int)); if (!f->calls) die(line, "out of memory"); }
    f->calls[f->ncalls++] = i; }
  else { Site *s = mem(sizeof *s); s->fn = i; s->ready = nglobal; s->line = line; s->next = sites; sites = s; }
}
static Type *subst(Type *t, Type **bind) {
  if (t->k == PARAM) return bind[t->sid];
  if ((t->k == STRUCT || t->k == ENUM) && t->base && generic(t)) { Type *a[4]; for (int i = 0; i < t->ntargs; i++) a[i] = subst(t->targs[i], bind); return instantiate(t->base - 1, a); }
  if (t->k == STRUCT && t->tuple) { Type *e[8]; for (int i = 0; i < t->nf; i++) e[i] = subst(t->ft[i], bind); return tupletype(t->nf, e); }
  if (t->k == LIST) return listof(subst(t->elem, bind));
  if (t->k == MAP) return mapof(t->key, subst(t->elem, bind));
  if (t->k == FUNC) { FnType *f = (FnType*)t; Type *a[16]; for (int i = 0; i < f->n; i++) a[i] = subst(f->arg[i], bind); return fntype(f->n, a, subst(f->ret, bind)); }
  return t; }
static int unify(Type *p, Type *t, Type **bind);
static int unify(Type *p, Type *t, Type **bind) {
  if ((p->k == STRUCT || p->k == ENUM) && p->base && generic(p)) { if (t->k != p->k || t->base != p->base) return 0;
    for (int i = 0; i < p->ntargs; i++) if (!unify(p->targs[i], t->targs[i], bind)) return 0; return 1; }
  if (p->k == STRUCT && p->tuple && generic(p)) { if (t->k != STRUCT || !t->tuple || t->nf != p->nf) return 0;
    for (int i = 0; i < p->nf; i++) if (!unify(p->ft[i], t->ft[i], bind)) return 0; return 1; }
  if (p->k == PARAM) { if (!bind[p->sid]) bind[p->sid] = t; return bind[p->sid] == t; }
  if (!generic(p)) return p == t || (p == &tf && t == &ti);
  if (p->k != t->k) return 0;
  if (p->k == LIST || p->k == MAP) return unify(p->elem, t->elem, bind);
  FnType *a = (FnType*)p, *b = (FnType*)t; if (a->n != b->n) return 0;
  for (int i = 0; i < a->n; i++) if (!unify(a->arg[i], b->arg[i], bind)) return 0;
  return unify(a->ret, b->ret, bind); }
static Node *clone(Node *n, Type **bind) {
  if (!n) return 0; Node *c = mem(sizeof *c); *c = *n; if (c->decl && c->op == S_LET) c->decl = subst(c->decl, bind);
  c->a = clone(n->a, bind); c->b = clone(n->b, bind); c->c = clone(n->c, bind); c->d = clone(n->d, bind); c->next = clone(n->next, bind);
  if (n->op == E_LAMBDA) {   /* each copy of a generic function needs its own anonymous functions */
    if (nfn >= MAXF) die(n->line, "too many functions");
    int i = nfn++; Fn *f = &fns[i], *o = &fns[n->d->fn]; *f = *o; f->calls = 0; f->ncalls = f->capcalls = 0; f->caps = 0; f->ncap = 0; f->checked = 0;
    for (int k = 0; k < f->n; k++) f->pt[k] = subst(o->pt[k], bind);
    f->ret = subst(o->ret, bind); f->body = clone(o->body, bind); c->d = node(0, n->line); c->d->fn = i; }
  return c; }
/* generic functions are compiled once for each set of types they are used with */
static int instance(int g, Type **bind, int line) {
  for (int i = 0; i < nfn; i++) if (fns[i].origin == g + 1 && !memcmp(fns[i].bind, bind, sizeof fns[i].bind)) return i;
  if (nfn >= MAXF) die(line, "too many generic instances");
  int at = nfn++; Fn *f = &fns[at], *s = &fns[g];   /* reserve the slot: cloning may add functions */
  *f = *s; f->calls = 0; f->ncalls = f->capcalls = 0; f->ntp = 0; f->origin = g + 1; memcpy(f->bind, bind, sizeof f->bind);
  for (int i = 0; i < f->n; i++) f->pt[i] = subst(s->pt[i], bind);
  f->ret = subst(s->ret, bind); f->body = clone(s->body, bind); return at; }
static Type *indirect(Node *e, Type *t, Node *a) {
  FnType *f = (FnType*)t; int n = 0; for (Node *x = a; x; x = x->next) n++;
  if (n != f->n) die(e->line, "this function takes %d argument(s), got %d", f->n, n);
  for (int k = 0; a; a = a->next, k++) expect(a, f->arg[k], "argument");
  return f->ret; }
static int nargs(Node *a);
static Type *subst(Type *t, Type **bind);
static int unify(Type *p, Type *t, Type **bind);
static Type *infer(Node *e, int g, Type *want, Type **fields, int n, Node *args, const char *what) {
  Type *bind[4] = {0}; if (want && want->base == g + 1) memcpy(bind, want->targs, sizeof bind);
  int count = 0; for (Node *x = args; x; x = x->next) count++;
  if (count != n) die(e->line, "%s takes %d value(s), got %d", what, n, count);
  int k = 0; for (Node *x = args; x; x = x->next, k++) {
    int ready = 1; if (generic(fields[k])) { for (int i = 0; i < gens[g].ntp; i++) ready = ready && bind[i]; }
    if (ready) expect(x, generic(fields[k]) ? subst(fields[k], bind) : fields[k], "value");
    else { Type *t = check(x, 0); if (!unify(fields[k], t, bind)) die(x->line, "value must be %s, but got %s", tname(fields[k]), tname(t)); } }
  for (int i = 0; i < gens[g].ntp; i++) if (!bind[i] || bind[i] == &tv) die(e->line, "can't tell what type %s is here; give the variable a type, like: let x: %s<...> = ...", gens[g].tp[i], gens[g].name);
  return instantiate(g, bind); }
static Type *enum_value(Node *e, Type *want) {
  Type *u = e->decl; int g = -1;
  if (!u) { g = findgen(e->d->s); u = template_of(g); }
  int v = 0; while (v < u->nf && strcmp(u->field[v], e->s)) v++;
  if (v == u->nf) die(e->line, "%s has no value '%s'", e->d->s, e->s);
  if (!u->vn[v] && e->user) die(e->line, "%s.%s carries no data", e->d->s, e->s);
  if (u->vn[v] && !e->user) die(e->line, "%s.%s needs its data in brackets", e->d->s, e->s);
  e->fn = v;
  if (g >= 0) return infer(e, g, want, u->vt[v], u->vn[v], e->a, e->s);
  if (nargs(e->a) != u->vn[v]) die(e->line, "%s takes %d value(s), got %d", e->s, u->vn[v], nargs(e->a));
  int k = 0; for (Node *x = e->a; x; x = x->next, k++) expect(x, u->vt[v][k], "value");
  return u; }
static Type *user_call(Node *e) {
  const char *f = e->s; int n = nargs(e->a); Node *a = e->a;
  #define ARGS(k) if (n != k) die(e->line, "%s takes %d argument(s), got %d", f, k, n)
  Type *u = findstruct(f);
  if (u && u->k == STRUCT) { ARGS(u->nf); for (int k = 0; a; a = a->next, k++) expect(a, u->ft[k], u->field[k]); return u; }
  int i = findfn(f); if (i < 0) die(e->line, "unknown function '%s'", f);
  ARGS(fns[i].n);
  if (fns[i].ntp) { Type *bind[4] = {0};
    for (int k = 0; a; a = a->next, k++) { Type *p = fns[i].pt[k];
      if (!generic(p)) expect(a, p, "argument");
      else { Type *t = check(a, 0); if (!unify(p, t, bind)) die(a->line, "argument must be %s, but got %s", tname(p), tname(t)); } }
    for (int k = 0; k < fns[i].ntp; k++) if (!bind[k] || bind[k] == &tv) die(e->line, "can't tell what type %s is here", fns[i].tp[k]->name);
    i = instance(i, bind, e->line); }
  else for (int k = 0; a; a = a->next, k++) expect(a, fns[i].pt[k], "argument");
  e->fn = i; reaches(i, e->line);
  return fns[i].ret;
  #undef ARGS
}
static Type *expected;   /* the type wanted from the call being checked */
static Type *call(Node *e) {
  const char *f = e->s; int n = nargs(e->a); Node *a = e->a;
  #define ARGS(k) if (n != k) die(e->line, "%s takes %d argument(s), got %d", f, k, n)
  if (!strcmp(f, "$str")) { e->s = "str"; f = e->s; e->user = -1; }
  if (e->user >= 0) {
  Sym *v = lookup(f);
  if (v && v->type->k == FUNC) { capture(v); if (v->global) uses_global(v->id); e->sym = v; return indirect(e, v->type, a); }
    Type *u = findstruct(f);
    if (findfn(f) >= 0 || (u && !u->tuple)) { e->user = 1; return user_call(e); }
    int g = findgen(f);
    if (g >= 0 && gens[g].kind == STRUCT) { e->user = 1; Type *t = template_of(g); e->decl = 0;
      Type *r = infer(e, g, expected, t->ft, t->nf, e->a, f); return r; } }
  if (!strcmp(f, "print")) { for (; a; a = a->next) { Type *t = check(a, 0); if (t == &tv || t->k == FUNC) die(a->line, "can't print %s", tname(t)); } return &tv; }
  if (!strcmp(f, "len")) { ARGS(1); Type *t = check(a, 0); if (t != &ts && t->k != LIST && t->k != MAP) die(e->line, "len needs a string, list or map"); return &ti; }
  if (!strcmp(f, "has") || !strcmp(f, "remove")) { ARGS(2); Type *t = check(a, 0); if (t->k != MAP) die(e->line, "%s needs a map", f); expect(a->next, t->key, "key"); return *f == 'h' ? &tb : &tv; }
  if (!strcmp(f, "keys")) { ARGS(1); Type *t = check(a, 0); if (t->k != MAP) die(e->line, "keys needs a map"); return listof(t->key); }
  if (!strcmp(f, "read_file")) { ARGS(1); expect(a, &ts, "file name"); return &ts; }
  if (!strcmp(f, "file_exists")) { ARGS(1); expect(a, &ts, "file name"); return &tb; }
  if (!strcmp(f, "write_file") || !strcmp(f, "append_file")) { ARGS(2); expect(a, &ts, "file name"); expect(a->next, &ts, "file text"); return &tv; }
  if (!strcmp(f, "push")) { ARGS(2); Type *t = check(a, 0); if (t->k != LIST) die(e->line, "push needs a list"); expect(a->next, t->elem, "pushed value"); return &tv; }
  if (!strcmp(f, "pop")) { ARGS(1); Type *t = check(a, 0); if (t->k != LIST) die(e->line, "pop needs a list"); return t->elem; }
  if (!strcmp(f, "str")) { ARGS(1); Type *t = check(a, 0); if (t == &tv || t->k == FUNC) die(e->line, "str can't convert %s", tname(t)); return &ts; }
  if (!strcmp(f, "to_int")) { ARGS(1); Type *t = check(a, 0); if (!num(t) && t != &ts) die(e->line, "to_int needs a number or string"); return &ti; }
  if (!strcmp(f, "to_float")) { ARGS(1); Type *t = check(a, 0); if (!num(t) && t != &ts) die(e->line, "to_float needs a number or string"); return &tf; }
  if (!strcmp(f, "sqrt")) { ARGS(1); expect(a, &tf, "sqrt argument"); return &tf; }
  if (!strcmp(f, "read_line")) { ARGS(0); return &ts; }
  if (!builtin(f) && a) { Type *o = check(a, 0);   /* obj.field(x) where the field holds a function */
    if (o->k == STRUCT) for (int k = 0; k < o->nf; k++) if (!strcmp(o->field[k], f) && o->ft[k]->k == FUNC) { e->decl = o; e->fn = k; return indirect(e, o->ft[k], a->next); } }
  if (!strcmp(f, "abs") || !strcmp(f, "min") || !strcmp(f, "max") || !strcmp(f, "clamp")) { ARGS((*f=='a' ? 1 : *f=='c' ? 3 : 2)); int fl = 0;
    for (; a; a = a->next) { Type *t = check(a, 0); if (!num(t)) die(a->line, "%s needs numbers", f); fl |= t == &tf; } return fl ? &tf : &ti; }
  if (!strcmp(f, "spawn")) { ARGS(1); Type *w = fntype(0, 0 ? 0 : (Type*[1]){0}, &ts); Type *t = check(a, w);
    if (t != w) die(e->line, "spawn needs a function like fn() -> string, got %s", tname(t)); return &ti; }
  if (!strcmp(f, "await")) { ARGS(1); expect(a, &ti, "task"); return &ts; }
  if (!strcmp(f, "insert")) { ARGS(3); Type *t = check(a, 0); if (t->k != LIST) die(e->line, "insert needs a list"); expect(a->next, &ti, "position"); expect(a->next->next, t->elem, "inserted value"); return &tv; }
  if (!strcmp(f, "remove_at")) { ARGS(2); Type *t = check(a, 0); if (t->k != LIST) die(e->line, "remove_at needs a list"); expect(a->next, &ti, "position"); return t->elem; }
  if (!strcmp(f, "slice")) { ARGS(3); Type *t = check(a, 0); if (t->k != LIST) die(e->line, "slice needs a list (use substring for text)"); expect(a->next, &ti, "start"); expect(a->next->next, &ti, "end"); return t; }
  if (!strcmp(f, "contains")) { ARGS(2); Type *t = check(a, 0); if (t != &ts && t->k != LIST) die(e->line, "contains needs a string or list"); expect(a->next, t == &ts ? &ts : t->elem, "searched value"); return &tb; }
  if (!strcmp(f, "get")) { ARGS(3); Type *t = check(a, 0); if (t->k != MAP) die(e->line, "get needs a map"); expect(a->next, t->key, "key"); expect(a->next->next, t->elem, "fallback"); return t->elem; }
  if (!strcmp(f, "run") || !strcmp(f, "run_bytes")) { ARGS(2); expect(a, &ts, "program"); expect(a->next, listof(&ts), "arguments"); Type *r[2] = {&ti, f[3] ? listof(&ti) : &ts}; return tupletype(2, r); }
  if (!strcmp(f, "sort") && n == 2) { Type *t = check(a, 0); if (t->k != LIST) die(e->line, "sort needs a list");
    Type *two[2] = {t->elem, t->elem}; expect(a->next, fntype(2, two, &tb), "the comparison"); return &tv; }
  if (!strcmp(f, "sort") || !strcmp(f, "reverse")) { ARGS(1); Type *t = check(a, 0);
    if (t->k != LIST || (*f=='s' && !num(t->elem) && t->elem != &ts)) die(e->line, "%s needs a list%s", f, *f=='s' ? " of numbers or strings" : ""); return &tv; }
  int nat = findnative(f);
  if (nat >= 0) { const Native *x = &natives[nat]; ARGS((int)strlen(x->args));
    for (int k = 0; a; a = a->next, k++) { char c = x->args[k]; expect(a, c=='p'?&tptr:c=='I'?listof(&ti):c=='L'?listof(&ts):c=='i'?&ti:c=='f'?&tf:c=='s'?&ts:&tb, "argument"); }
    if (x->gfx) uses_gfx = 1;
    return x->ret=='p'?&tptr:x->ret=='I'?listof(&ti):x->ret=='L'?listof(&ts):x->ret=='i'?&ti:x->ret=='f'?&tf:x->ret=='s'?&ts:x->ret=='b'?&tb:&tv; }
  die(e->line, "unknown function '%s'", f); return 0;
}
static void check_lambda(int i);
static Type *check(Node *e, Type *want) {
  Type *t = &tv, *a, *b;
  switch (e->op) {
  case E_INT: errno = 0; strtoll(e->s, 0, 10); if (errno) die(e->line, "integer is too big"); t = &ti; break;
  case E_FLOAT: t = &tf; break;
  case E_STR: t = &ts; break;
  case E_BOOL: t = &tb; break;
  case E_ENUM: t = enum_value(e, want); break;
  case E_TUPLE: { Type *el[8]; int n = 0; Type *w = want && want->k == STRUCT && want->tuple ? want : 0;
    for (Node *x = e->a; x; x = x->next, n++) { if (n >= 8) die(e->line, "too many values");
      if (w && n < w->nf) { expect(x, w->ft[n], "returned value"); el[n] = w->ft[n]; } else { el[n] = check(x, 0); if (el[n] == &tv) die(x->line, "this gives no value"); } }
    t = tupletype(n, el); break; }
  case E_PICK: { a = check(e->a, 0); if (a->k != STRUCT || !a->tuple) die(e->line, "only several returned values can be unpacked, not %s", tname(a));
    t = a->ft[e->fn]; break; }
  case E_LAMBDA: { int i = e->d->fn; check_lambda(i); t = fntype(fns[i].n, fns[i].pt, fns[i].ret); reaches(i, e->line); break; }
  case E_FNREF:
  case E_NAME: e->sym = lookup(e->s);
    if (!e->sym && findfn(e->s) >= 0) { int i = findfn(e->s); if (fns[i].ntp) die(e->line, "a generic function can't be used as a value");
      e->op = E_FNREF; e->fn = i; fns[i].asvalue = 1; reaches(i, e->line); t = fntype(fns[i].n, fns[i].pt, fns[i].ret); break; }
    if (!e->sym) die(e->line, "'%s' is not declared here", e->s);
    if (e->sym->type == &poison) longjmp(*recover, 1);
    capture(e->sym);
    if (e->sym->global) uses_global(e->sym->id); t = e->sym->type; break;
  case E_LIST: {
    Type *el = want && want->k == LIST ? want->elem : 0;
    if (!e->a) { if (!el) die(e->line, "empty list needs a type, like: var xs: [int] = []"); }
    for (Node *x = e->a; x; x = x->next) { if (!el) { el = check(x, 0); if (el == &tv) die(x->line, "a list can't hold nothing"); } else expect(x, el, "list item"); }
    t = listof(el); break; }
  case E_MAP: { Type *el = want && want->k == MAP ? want->elem : 0, *key = want && want->k == MAP ? want->key : 0;
    if (!e->a && !el) die(e->line, "empty map needs a type, like: var m: {string: int} = {}");
    for (Node *x = e->a; x; x = x->next->next) {
      if (!key) { key = check(x, 0); if (key != &ts && key != &ti) die(x->line, "map keys must be string or int"); } else expect(x, key, "map key");
      if (!el) { el = check(x->next, 0); if (el == &tv) die(x->line, "a map can't hold nothing"); } else expect(x->next, el, "map value"); }
    t = mapof(key, el); break; }
  case E_INDEX: a = check(e->a, 0); expect(e->b, a->k == MAP ? a->key : &ti, "index");
    if (a->k == MAP) t = a->elem; else if (a == &ts) t = &ts; else if (a->k == LIST) t = a->elem; else die(e->line, "can't index %s", tname(a)); break;
  case E_CALL: expected = want; t = call(e); break;
  case E_FIELD: { a = check(e->a, 0); if (a->k != STRUCT) die(e->line, "%s has no fields", tname(a));
    int k = 0; while (k < a->nf && strcmp(a->field[k], e->s)) k++;
    if (k == a->nf) die(e->line, "%s has no field '%s'", a->name, e->s);
    e->fn = k; t = a->ft[k]; break; }
  case E_UN:
    if (!strcmp(e->s, "not")) { expect(e->a, &tb, "'not' operand"); t = &tb; }
    else if (*e->s == '~') { expect(e->a, &ti, "'~' operand"); t = &ti; }
    else { t = check(e->a, 0); if (!num(t)) die(e->line, "can't negate %s", tname(t)); }
    break;
  case E_BIN: {
    const char *o = e->s;
    if (!strcmp(o,"and") || !strcmp(o,"or")) { expect(e->a, &tb, o); expect(e->b, &tb, o); t = &tb; break; }
    a = check(e->a, 0); b = check(e->b, !strcmp(o,"==") || !strcmp(o,"~=") ? a : 0);
    if (!strcmp(o,"..")) { if (a != &ts || b != &ts) die(e->line, "'..' joins strings; got %s and %s (use str())", tname(a), tname(b)); t = &ts; }
    else if (!strcmp(o,"==") || !strcmp(o,"~=")) { if (!(num(a) && num(b)) && !(a == b && a != &tv && a->k != FUNC)) die(e->line, "can't compare %s with %s", tname(a), tname(b)); t = &tb; }
    else if ((o[0]=='<' || o[0]=='>') && o[1] != o[0]) { if (!(num(a) && num(b)) && !(a == &ts && b == &ts)) die(e->line, "can't order %s and %s", tname(a), tname(b)); t = &tb; }
    else if (strchr("&|~", o[0]) || !strcmp(o,"<<") || !strcmp(o,">>")) { if (a != &ti || b != &ti) die(e->line, "'%s' only works on int", o); t = &ti; }
    else { if (!num(a) || !num(b)) die(e->line, "'%s' needs numbers, got %s and %s", o, tname(a), tname(b));
      if (!strcmp(o,"//") || !strcmp(o,"%")) { if (a != &ti || b != &ti) die(e->line, "'%s' only works on int", o); t = &ti; }
      else if (!strcmp(o,"/")) t = &tf; else t = (a == &tf || b == &tf) ? &tf : &ti; }
    break; }
  }
  return e->type = t;
}
static void stmts(Node *s);
static void one_stmt(Node *s);
static void scoped(Node *s) { Sym *m = scope; depth++; stmts(s); depth--; scope = m; }
static void stmts(Node *s) {
  for (; s; s = s->next) {
    jmp_buf here, *outer = recover; Sym *sc = scope; int d = depth, l = loops, c = cur;
    if (!setjmp(here)) { recover = &here; one_stmt(s); }
    else { scope = sc; depth = d; loops = l; cur = c;
      if (s->op == S_LET) { jmp_buf skip; if (!setjmp(skip)) { recover = &skip; s->sym = declare(s->s, &poison, 1, s->line); } } }
    recover = outer; }
}
static void one_stmt(Node *s) {
  switch (s->op) {
    case S_LET: { if (s->d) { Type *t = check(s->a, 0); if (t->k != STRUCT || !t->tuple || t->nf != s->d->fn) die(s->line, "expected %d values, got %s", s->d->fn, tname(t)); }
      Type *t = s->decl;
      if (t) expect(s->a, t, "initial value"); else { t = check(s->a, 0); if (t == &tv) die(s->line, "this gives no value"); }
      s->sym = declare(s->s, t, s->fn, s->line); break; }
    case S_ASSIGN: { Node *l = s->a; Type *t = check(l, 0);
      if (l->op == E_NAME && !l->sym->global && frame && l->sym->depth < frame->base) die(s->line, "'%s' is captured by value and can't be reassigned here (keep it in a list or struct)", l->s);
      if (l->op == E_NAME && !l->sym->mut) die(s->line, "'%s' can't be reassigned (use var)", l->s);
      if (l->op == E_INDEX && l->a->type == &ts) die(s->line, "strings can't be changed");
      expect(s->b, t, "assigned value"); break; }
    case S_TRY: { scoped(s->b); Sym *m = scope; depth++; s->sym = declare(s->s, &ts, 0, s->line); scoped(s->c); depth--; scope = m; break; }
    case S_MATCH: { Type *t = check(s->a, 0); if (t->k != ENUM && t != &ti && t != &ts) die(s->line, "match needs an enum, int or string");
      unsigned char seen[128] = {0};
      for (Node *c = s->b; c; c = c->next) {
        Sym *m = scope; depth++;
        for (Node *v = c->a; v; v = v->next) {
          if (t->k == ENUM) {
            const char *tn = t->base ? gens[t->base-1].name : t->name;
            if (v->op != E_ENUM || strcmp(v->d->s, tn)) die(v->line, "a case must be written like %s.%s", tn, t->field[0]);
            int i = 0; while (i < t->nf && strcmp(t->field[i], v->s)) i++;
            if (i == t->nf) die(v->line, "%s has no value '%s'", tn, v->s);
            v->fn = i; if (seen[i]++) die(v->line, "'%s' is handled twice", v->s);
            if (v->user) {
              if (c->a->next) die(v->line, "a case that names its data can only list one value");
              if (nargs(v->a) != t->vn[i]) die(v->line, "%s holds %d value(s)", v->s, t->vn[i]);
              int k = 0; for (Node *x = v->a; x; x = x->next, k++) { if (x->op != E_NAME) die(x->line, "expected a name for the data");
                x->sym = strcmp(x->s, "_") ? declare(x->s, t->vt[i][k], 0, x->line) : 0; } } }
          else { expect(v, t, "case value"); if (v->op != E_INT && v->op != E_STR) die(v->line, "a case must be a plain number or string"); } }
        scoped(c->b); depth--; scope = m; }
      if (s->fn) scoped(s->c);
      else if (t->k != ENUM) die(s->line, "match on %s needs an else", tname(t));
      else for (int k = 0; k < t->nf; k++) if (!seen[k]) die(s->line, "match is missing %s.%s", t->name, t->field[k]);
      break; }
    case S_IF: expect(s->a, &tb, "condition"); scoped(s->b); scoped(s->c); break;
    case S_WHILE: expect(s->a, &tb, "condition"); loops++; scoped(s->b); loops--; break;
    case S_FOR: case S_EACH: { Type *t = &ti;
      if (s->op == S_FOR) { expect(s->a, &ti, "loop start"); expect(s->c, &ti, "loop end"); if (s->d) expect(s->d, &ti, "loop step"); }
      else { Type *l = check(s->a, 0); if (l->k != LIST && l->k != MAP) die(s->line, "'for in' needs a list or map"); t = l->k == MAP ? l->key : s->c ? &ti : l->elem; }
      Sym *m = scope; depth++; s->sym = declare(s->s, t, 0, s->line); if (s->op == S_EACH && s->c) s->c->sym = declare(s->c->s, s->a->type->elem, 0, s->line); loops++; scoped(s->b); loops--; depth--; scope = m; break; }
    case S_RETURN: if (cur < 0) die(s->line, "'return' outside a function");
      if (fns[cur].ret == &tv) { if (s->a) die(s->line, "this function returns nothing"); }
      else { if (!s->a) die(s->line, "must return %s", tname(fns[cur].ret)); expect(s->a, fns[cur].ret, "return value"); }
      break;
    case S_BREAK: case S_CONTINUE: if (!loops) die(s->line, "not inside a loop"); break;
    case S_CHECK: expect(s->a, &tb, "check"); break;
    case S_EXPR: check(s->a, 0); break;
  }
}
static int breaks(Node *s) {
  for (; s; s = s->next) { if (s->op == S_BREAK) return 1;
    if (s->op == S_IF && (breaks(s->b) || breaks(s->c))) return 1;
    if (s->op == S_TRY && (breaks(s->b) || breaks(s->c))) return 1;
    if (s->op == S_MATCH) { if (breaks(s->c)) return 1; for (Node *c = s->b; c; c = c->next) if (breaks(c->b)) return 1; } }
  return 0;
}
static int returns(Node *s) {
  for (; s; s = s->next) {
    if (s->op == S_RETURN || (s->op == S_IF && s->c && returns(s->b) && returns(s->c))) return 1;
    if (s->op == S_EXPR && s->a->op == E_CALL && s->a->user <= 0 && (!strcmp(s->a->s, "error") || !strcmp(s->a->s, "exit"))) return 1;
    if (s->op == S_TRY && returns(s->b) && returns(s->c)) return 1;
    if (s->op == S_WHILE && s->a->op == E_BOOL && s->a->s[0] == 't' && !breaks(s->b)) return 1;
    if (s->op == S_MATCH) { int all = !s->fn || returns(s->c); for (Node *c = s->b; c; c = c->next) all = all && returns(c->b); if (all) return 1; } }
  return 0;
}
static void check_lambda(int i) {
  Fn *f = &fns[i]; Sym *sc = scope; int c = cur, d = depth, l = loops; jmp_buf *outer = recover, here;
  Frame me = { i, depth + 1, frame };
  f->ncap = 0; cur = i; depth++; loops = 0; frame = &me;
  if (!setjmp(here)) { recover = &here;
    for (int k = 0; k < f->n; k++) f->params[k] = declare(f->pn[k], f->pt[k], 0, f->line);
    stmts(f->body);
    if (f->ret != &tv && !returns(f->body)) die(f->line, "this function can finish without returning %s", tname(f->ret));
    f->checked = 1; }
  frame = me.up; scope = sc; cur = c; depth = d; loops = l; recover = outer;
  if (!f->checked) longjmp(*recover, 1);   /* already reported inside */
}

