/* ---------- code generation: one temporary per step, so order is left to right ---------- */
static Buf C; static int ntmp;
static int has_try, trydepth, tryids[64], looptry;   /* so return/break/continue leave try blocks cleanly */
static const char *vol(void) { return has_try ? " volatile" : ""; }
static void cstr(Buf *b, const char *s) { out(b, "\""); for (; *s; s++) { unsigned char c = *s;
  if (c < 32 || c > 126 || c=='"' || c=='\\' || c=='?') out(b, "\\%03o", c); else out(b, "%c", c); } out(b, "\""); }
static char *fmt(const char *f, ...) { char t[128]; va_list ap; va_start(ap, f); vsnprintf(t, sizeof t, f, ap); va_end(ap); return strcpy(mem(strlen(t)+1), t); }
static char *var(Sym *y) { return fmt("%c%d", y->global ? 'g' : 'v', y->id); }
static char *gen(Node *e);
/* show_N and eq_N functions are written on demand, one pair per type that needs them */
static Buf HP, H; static Type *shown[8192], *eqd[8192]; static int nshown, neqd;
static int show_fn(Type *t) {
  for (int i = 0; i < nshown; i++) if (shown[i] == t) return i;
  if (nshown >= 8192) die(0, "too many printed types");
  int id = nshown++; shown[id] = t; Buf b = {0};
  out(&HP, "static void show%d(Str*,%s,int);\n", id, ctype(t));
  out(&b, "static void show%d(Str*s,%s v,int d){\n", id, ctype(t));
  if (t == &ti) out(&b, "sb(s,s_i(v));");
  else if (t == &tf) out(&b, "sb(s,s_f(v));");
  else if (t == &tb) out(&b, "sb(s,s_b(v));");
  else if (t == &ts) out(&b, "if(d){sb(s,\"\\\"\");sb(s,v);sb(s,\"\\\"\");}else sb(s,v);");
  else if (t->k == ENUM && !t->boxed) out(&b, "sb(s,enum%d[v]);", t->sid);
  else if (t->k == ENUM) { out(&b, "if(d>12){sb(s,\"...\");return;}sb(s,enum%d[v->tag]);", t->sid);
    for (int v = 0; v < t->nf; v++) if (t->vn[v]) { out(&b, "if(v->tag==%d){sb(s,\"(\");", v);
      for (int k = 0; k < t->vn[v]; k++) { int e = show_fn(t->vt[v][k]); if (k) out(&b, "sb(s,\", \");"); out(&b, "show%d(s,v->a%d_%d,d+1);", e, v, k); }
      out(&b, "sb(s,\")\");}"); } }
  else if (t->k == FUNC) out(&b, "sb(s,\"<fn>\");");
  else { out(&b, "if(d>12){sb(s,\"...\");return;}\n");
    if (t->k == LIST) { int e = show_fn(t->elem); out(&b, "sb(s,\"[\");for(long long i=0;i<v->len;i++){if(i)sb(s,\", \");show%d(s,((%s*)v->data)[i],d+1);}sb(s,\"]\");", e, ctype(t->elem)); }
    else if (t->k == MAP) { int k = show_fn(t->key), e = show_fn(t->elem); out(&b, "ari_compact(v);sb(s,\"{\");for(long long i=0;i<v->keys->len;i++){if(i)sb(s,\", \");show%d(s,((%s*)v->keys->data)[i],d+1);sb(s,\": \");show%d(s,((%s*)v->vals->data)[i],d+1);}sb(s,\"}\");", k, ctype(t->key), e, ctype(t->elem)); }
    else { out(&b, "sb(s,\"%s(\");", t->tuple ? "" : t->name);
      for (int i = 0; i < t->nf; i++) { int e = show_fn(t->ft[i]); if (i) out(&b, "sb(s,\", \");"); if (!t->tuple) out(&b, "sb(s,\"%s: \");", t->field[i]); out(&b, "show%d(s,v->m%d,d+1);", e, i); }
      out(&b, "sb(s,\")\");"); } }
  out(&H, "%s\n}\n", b.s); return id;
}
static int eq_fn(Type *t) {
  for (int i = 0; i < neqd; i++) if (eqd[i] == t) return i;
  if (neqd >= 8192) die(0, "too many compared types");
  int id = neqd++; eqd[id] = t; Buf b = {0};
  out(&HP, "static _Bool eq%d(%s,%s,int);\n", id, ctype(t), ctype(t));
  out(&b, "static _Bool eq%d(%s a,%s c,int d){\n", id, ctype(t), ctype(t));
  if (t == &ts) out(&b, "return !strcmp(a,c);");
  else if (t->k == FUNC || t->k < LIST || (t->k == ENUM && !t->boxed)) out(&b, "return a==c;");
  else if (t->k == ENUM) { out(&b, "if(a==c)return 1;if(d>1000)ari_fail(\"values are nested too deeply to compare\",0);if(a->tag!=c->tag)return 0;");
    for (int v = 0; v < t->nf; v++) for (int k = 0; k < t->vn[v]; k++) { int e = eq_fn(t->vt[v][k]); out(&b, "if(a->tag==%d&&!eq%d(a->a%d_%d,c->a%d_%d,d+1))return 0;", v, e, v, k, v, k); }
    out(&b, "return 1;"); }
  else { out(&b, "if(a==c)return 1;if(d>1000)ari_fail(\"values are nested too deeply to compare\",0);\n");
    if (t->k == LIST) { int e = eq_fn(t->elem); out(&b, "if(a->len!=c->len)return 0;for(long long i=0;i<a->len;i++)if(!eq%d(((%s*)a->data)[i],((%s*)c->data)[i],d+1))return 0;", e, ctype(t->elem), ctype(t->elem)); }
    else if (t->k == MAP) { int e = eq_fn(t->elem); out(&b, "ari_compact(a);ari_compact(c);if(a->keys->len!=c->keys->len)return 0;for(long long i=0;i<a->keys->len;i++){long long j=ari_find(c,ARI_K(((%s*)a->keys->data)[i]));if(j<0||!eq%d(((%s*)a->vals->data)[i],((%s*)c->vals->data)[j],d+1))return 0;}", ctype(t->key), e, ctype(t->elem), ctype(t->elem)); }
    else for (int i = 0; i < t->nf; i++) { int e = eq_fn(t->ft[i]); out(&b, "if(!eq%d(a->m%d,c->m%d,d+1))return 0;", e, i, i); }
    out(&b, "return 1;"); }
  out(&H, "%s\n}\n", b.s); return id;
}
static char *temp(Type *t);
/* lessN calls a program's comparison on two list items of one type */
static Type *lessd[8192]; static int nlessd;
static int less_fn(Type *t) {
  for (int i = 0; i < nlessd; i++) if (lessd[i] == t) return i;
  if (nlessd >= 8192) die(0, "too many sorted types");
  int id = nlessd++; lessd[id] = t;
  out(&HP, "static _Bool less%d(Clo*,const char*,const char*);\n", id);
  out(&H, "static _Bool less%d(Clo*f,const char*a,const char*b){return ((_Bool(*)(Clo*,%s,%s))f->code)(f,*(%s*)a,*(%s*)b);}\n", id, ctype(t), ctype(t), ctype(t), ctype(t));
  return id;
}
static char *tostr(Type *t, const char *v) { int f = show_fn(t); char *r = temp(&ts); out(&C, "{Str s={0};sb(&s,\"\");show%d(&s,%s,0);%s=s.p;}\n", f, v, r); return r; }
static char *temp(Type *t) { char *n = fmt("t%d", ++ntmp); out(&C, "%s %s;\n", ctype(t), n); return n; }
static char *conv(Node *e, Type *to) { char *v = gen(e); return to == &tf && e->type == &ti ? fmt("(double)%s", v) : v; }
static char *gen_user(Node *e) {   /* a struct constructor or one of the program's own functions */
  Node *x = e->a; char *v[16], *r; const char *o = e->s; int l = e->line; (void)l;
    Type *u = findgen(o) >= 0 && findfn(o) < 0 ? e->type : findstruct(o);
    if (u && u->k == STRUCT) { char *w[128]; int k = 0; for (; x; x = x->next, k++) w[k] = conv(x, u->ft[k]);
      r = temp(u); out(&C, "%s=ari_gc(sizeof(*%s));\n", r, r); for (int i = 0; i < k; i++) out(&C, "%s->m%d=%s;\n", r, i, w[i]); return r; }
    Fn *f = &fns[e->fn]; int n = 0; for (; x; x = x->next, n++) v[n] = conv(x, f->pt[n]);
    r = f->ret == &tv ? 0 : temp(f->ret); out(&C, "ari_site[depth]=%d;\n", l); if (r) out(&C, "%s=", r);
    out(&C, "f%d(", e->fn); for (int i = 0; i < n; i++) out(&C, "%s%s", i?",":"", v[i]); out(&C, ");\n"); return r;
}
static char *gen(Node *e) {
  char *r, *a, *b; int l = e->line; const char *o = e->s;
  switch (e->op) {
  case E_INT: r = temp(&ti); out(&C, "%s=%lldLL;\n", r, strtoll(e->s,0,10)); return r;
  case E_FLOAT: r = temp(&tf); out(&C, "%s=%.17g;\n", r, strtod(e->s,0)); return r;
  case E_STR: r = temp(&ts); out(&C, "%s=", r); cstr(&C, e->s); out(&C, ";\n"); return r;
  case E_BOOL: r = temp(&tb); out(&C, "%s=%d;\n", r, *e->s=='t'); return r;
  case E_NAME: r = temp(e->type); out(&C, "%s=%s;\n", r, var(e->sym)); return r;
  case E_LIST: { Type *el = e->type->elem; r = temp(e->type); out(&C, "%s=ari_new(sizeof(%s));\n", r, ctype(el));
    for (Node *x = e->a; x; x = x->next) { a = conv(x, el); out(&C, "*(%s*)ari_push(%s)=%s;\n", ctype(el), r, a); } return r; }
  case E_MAP: { Type *el = e->type->elem; r = temp(e->type); out(&C, "%s=ari_map(sizeof(%s),%d);\n", r, ctype(el), e->type->key == &ti);
    for (Node *x = e->a; x; x = x->next->next) { a = gen(x); b = conv(x->next, el); out(&C, "*(%s*)ari_put(%s,ARI_K(%s))=%s;\n", ctype(el), r, a, b); } return r; }
  case E_INDEX: a = gen(e->a); b = gen(e->b); r = temp(e->type);
    if (e->a->type->k == MAP) out(&C, "%s=*(%s*)ari_get(%s,ARI_K(%s),%d);\n", r, ctype(e->type), a, b, l);
    else if (e->a->type == &ts) out(&C, "%s=ari_char(%s,%s,%d);\n", r, a, b, l);
    else out(&C, "%s=*(%s*)ari_at(%s,%s,%d);\n", r, ctype(e->type), a, b, l);
    return r;
  case E_TEMP: return e->s;   /* a part of an assignment target, already computed */
  case E_ENUM: { r = temp(e->type); if (!e->type->boxed) { out(&C, "%s=%d;\n", r, e->fn); return r; }
    out(&C, "%s=ari_gc(sizeof(*%s));%s->tag=%d;\n", r, r, r, e->fn); int k = 0;
    for (Node *x = e->a; x; x = x->next, k++) { a = conv(x, e->type->vt[e->fn][k]); out(&C, "%s->a%d_%d=%s;\n", r, e->fn, k, a); } return r; }
  case E_FNREF: r = temp(e->type); out(&C, "%s=(Clo*)&fv%d;\n", r, e->fn); return r;
  case E_LAMBDA: { int i = e->d->fn; Fn *f = &fns[i]; r = temp(e->type);
    out(&C, "{struct E%d*z=ari_gc(sizeof*z);z->code=(void*)f%d;", i, i);
    for (int k = 0; k < f->ncap; k++) out(&C, "z->c%d=v%d;", k, f->caps[k]->id);
    out(&C, "%s=(Clo*)z;}\n", r); return r; }
  case E_TUPLE: { r = temp(e->type); out(&C, "%s=ari_gc(sizeof(*%s));\n", r, r); int k = 0;
    for (Node *x = e->a; x; x = x->next, k++) { a = conv(x, e->type->ft[k]); out(&C, "%s->m%d=%s;\n", r, k, a); } return r; }
  case E_PICK: case E_FIELD: a = gen(e->a); r = temp(e->type); out(&C, "%s=%s->m%d;\n", r, a, e->fn); return r;
  case E_UN: a = gen(e->a); r = temp(e->type);
    if (*o=='n') out(&C, "%s=!%s;\n", r, a); else if (*o=='~') out(&C, "%s=~%s;\n", r, a); else if (e->type == &ti) out(&C, "%s=ari_sub(0,%s,%d);\n", r, a, l); else out(&C, "%s=-%s;\n", r, a);
    return r;
  case E_BIN:
    if (!strcmp(o,"and") || !strcmp(o,"or")) { a = gen(e->a); r = temp(&tb); out(&C, "%s=%s;\nif(%s%s){\n", r, a, *o=='o'?"!":"", r);
      b = gen(e->b); out(&C, "%s=%s;\n}\n", r, b); return r; }
    a = gen(e->a); b = gen(e->b); r = temp(e->type);
    if (!strcmp(o,"^")) { if (e->type == &ti) out(&C, "%s=ari_ipow(%s,%s,%d);\n", r, a, b, l); else out(&C, "%s=pow(%s,%s);\n", r, a, b); }
    else if (!strcmp(o,"<<") || !strcmp(o,">>")) out(&C, "if(%s<0||%s>63)ari_fail(\"shift must be 0 to 63\",%d);\n%s=(long long)((unsigned long long)%s%s%s);\n", b, b, l, r, a, o, b);
    else if (strchr("&|~", *o) && o[1] == 0) out(&C, "%s=%s%s%s;\n", r, a, *o=='~' ? "^" : o, b);
    else if ((!strcmp(o,"==") || !strcmp(o,"~=")) && e->a->type == e->b->type && e->a->type->k >= LIST) { int q = eq_fn(e->a->type); out(&C, "%s=%seq%d(%s,%s,0);\n", r, *o=='~' ? "!" : "", q, a, b); }
    else if (!strcmp(o,"..")) out(&C, "%s=ari_join(%s,%s);\n", r, a, b);
    else if (!strcmp(o,"/")) out(&C, "if((double)%s==0)ari_fail(\"divide by zero\",%d);\n%s=(double)%s/(double)%s;\n", b, l, r, a, b);
    else if (e->type == &ti) out(&C, "%s=ari_%s(%s,%s,%d);\n", r, *o=='+'?"add":*o=='-'?"sub":*o=='*'?"mul":*o=='%'?"mod":"div", a, b, l);
    else if (e->a->type == &ts) out(&C, "%s=strcmp(%s,%s)%s0;\n", r, a, b, *o=='~'?"!=":o);
    else out(&C, "%s=%s%s%s;\n", r, a, *o=='~'?"!=":o, b);
    return r;
  case E_CALL: {
    Node *x = e->a; char *v[16];
    if (e->sym || e->decl) { char *fp, *w[16]; int k = 0;
      if (e->sym) { fp = temp(e->sym->type); out(&C, "%s=%s;\n", fp, var(e->sym)); }
      else { char *obj = gen(x); fp = temp(e->decl->ft[e->fn]); out(&C, "%s=%s->m%d;\n", fp, obj, e->fn); x = x->next; }
      FnType *ft = (FnType*)(e->sym ? e->sym->type : e->decl->ft[e->fn]);
      for (; x; x = x->next, k++) w[k] = conv(x, ft->arg[k]);
      r = ft->ret == &tv ? 0 : temp(ft->ret); out(&C, "ari_site[depth]=%d;\n", l); if (r) out(&C, "%s=", r);
      out(&C, "((%s(*)(Clo*", ctype(ft->ret)); for (int i = 0; i < k; i++) out(&C, ",%s", ctype(ft->arg[i]));
      out(&C, "))%s->code)(%s", fp, fp); for (int i = 0; i < k; i++) out(&C, ",%s", w[i]); out(&C, ");\n"); return r; }
    if (e->user > 0) return gen_user(e);
    if (!strcmp(o,"str") && x->type->k >= LIST) { a = gen(x); return tostr(x->type, a); }
    if (!strcmp(o,"print")) { int n = nargs(x), i = 0; char **p = mem(n * sizeof *p); for (Node *y = x; y; y = y->next) p[i++] = gen(y);
      for (i = 0; x; x = x->next, i++) { if (i) out(&C, "putchar(' ');\n"); if (x->type->k >= LIST) { char *z = tostr(x->type, p[i]); out(&C, "w_s(%s);\n", z); } else out(&C, "SHOW(%s);\n", p[i]); } out(&C, "putchar('\\n');\n"); return 0; }
    if (!strcmp(o,"has")) { a = gen(x); b = gen(x->next); r = temp(&tb); out(&C, "%s=ari_find(%s,ARI_K(%s))>=0;\n", r, a, b); return r; }
    if (!strcmp(o,"remove")) { a = gen(x); b = gen(x->next); out(&C, "ari_remove(%s,ARI_K(%s));\n", a, b); return 0; }
    if (!strcmp(o,"keys")) { a = gen(x); r = temp(e->type); out(&C, "%s=ari_keys(%s);\n", r, a); return r; }
    if (!strcmp(o,"read_file")) { a = gen(x); r = temp(&ts); out(&C, "%s=ari_read_file(%s,%d);\n", r, a, l); return r; }
    if (!strcmp(o,"file_exists")) { a = gen(x); r = temp(&tb); out(&C, "%s=ari_exists(%s);\n", r, a); return r; }
    if (!strcmp(o,"write_file") || !strcmp(o,"append_file")) { a = gen(x); b = gen(x->next); out(&C, "ari_write(%s,%s,\"%sb\",%d);\n", a, b, *o=='w'?"w":"a", l); return 0; }
    if (!strcmp(o,"push")) { a = gen(x); b = conv(x->next, x->type->elem); out(&C, "*(%s*)ari_push(%s)=%s;\n", ctype(x->type->elem), a, b); return 0; }
    if (!strcmp(o,"pop")) { a = gen(x); r = temp(e->type); out(&C, "%s=*(%s*)ari_pop(%s,%d);\n", r, ctype(e->type), a, l); return r; }
    if (!strcmp(o,"len")) { a = gen(x); r = temp(&ti); out(&C, x->type == &ts ? "%s=(long long)ari_slen(%s);\n" : x->type->k == MAP ? "%s=ari_maplen(%s);\n" : "%s=%s->len;\n", r, a); return r; }
    if (!strcmp(o,"str")) { a = gen(x); r = temp(&ts); out(&C, "%s=STR(%s);\n", r, a); return r; }
    if (!strcmp(o,"to_int") || !strcmp(o,"to_float")) { a = gen(x); r = temp(e->type); int f = o[3]=='f';
      if (x->type == &ts) out(&C, "%s=ari_parse_%s(%s,%d);\n", r, f?"f":"i", a, l);
      else if (!f && x->type == &tf) out(&C, "%s=ari_trunc(%s,%d);\n", r, a, l);
      else out(&C, "%s=%s;\n", r, a);
      return r; }
    if (!strcmp(o,"sqrt")) { a = conv(x, &tf); r = temp(&tf); out(&C, "if(%s<0)ari_fail(\"sqrt of a negative\",%d);\n%s=sqrt(%s);\n", a, l, r, a); return r; }
    if (!strcmp(o,"read_line")) { r = temp(&ts); out(&C, "%s=ari_read();\n", r); return r; }
    if (!strcmp(o,"abs") || !strcmp(o,"min") || !strcmp(o,"max") || !strcmp(o,"clamp")) { char *p = conv(x, e->type), *q = x->next ? conv(x->next, e->type) : 0; r = temp(e->type);
      if (*o=='c') { char *h = conv(x->next->next, e->type); out(&C, "%s=%s<%s?%s:%s>%s?%s:%s;\n", r, p, q, q, p, h, h, p); }
      else if (q) out(&C, "%s=%s%s%s?%s:%s;\n", r, p, o[1]=='i' ? "<" : ">", q, p, q);
      else if (e->type == &ti) out(&C, "%s=%s<0?ari_sub(0,%s,%d):%s;\n", r, p, p, l, p); else out(&C, "%s=fabs(%s);\n", r, p);
      return r; }
    if (!strcmp(o,"insert")) { Type *el = x->type->elem; a = gen(x); b = gen(x->next); char *v2 = conv(x->next->next, el); out(&C, "{%s*z=ari_insert(%s,%s,%d);*z=%s;}\n", ctype(el), a, b, l, v2); return 0; }
    if (!strcmp(o,"remove_at")) { a = gen(x); b = gen(x->next); r = temp(e->type); out(&C, "%s=*(%s*)ari_at(%s,%s,%d);\nari_delete(%s,%s);\n", r, ctype(e->type), a, b, l, a, b); return r; }
    if (!strcmp(o,"slice")) { a = gen(x); b = gen(x->next); char *z = gen(x->next->next); r = temp(e->type); out(&C, "%s=ari_slice(%s,%s,%s,%d);\n", r, a, b, z, l); return r; }
    if (!strcmp(o,"contains")) { a = gen(x); Type *t = x->type; b = conv(x->next, t == &ts ? &ts : t->elem); r = temp(&tb);
      if (t == &ts) out(&C, "%s=strstr(%s,%s)!=0;\n", r, a, b);
      else { int q = eq_fn(t->elem); out(&C, "%s=0;for(long long i=0;i<%s->len&&!%s;i++)%s=eq%d(((%s*)%s->data)[i],%s,0);\n", r, a, r, r, q, ctype(t->elem), a, b); }
      return r; }
    if (!strcmp(o,"get")) { Type *m = x->type; a = gen(x); b = gen(x->next); char *z = conv(x->next->next, m->elem); r = temp(m->elem);
      out(&C, "{long long j=ari_find(%s,ARI_K(%s));%s=j<0?%s:((%s*)%s->vals->data)[j];}\n", a, b, r, z, ctype(m->elem), a); return r; }
    if (!strcmp(o,"run") || !strcmp(o,"run_bytes")) { a = gen(x); b = gen(x->next); r = temp(e->type); out(&C, "%s=ari_gc(sizeof(*%s));%s->m1=ari_%s(%s,%s,&%s->m0,%d);\n", r, r, r, o, a, b, r, l); return r; }
    if (!strcmp(o,"spawn")) { a = gen(x); r = temp(&ti); out(&C, "ari_site[depth]=%d;\n", l); out(&C, "%s=ari_spawn(%s,%d);\n", r, a, l); return r; }
    if (!strcmp(o,"await")) { a = gen(x); r = temp(&ts); out(&C, "%s=ari_await(%s,%d);\n", r, a, l); return r; }
    if (!strcmp(o,"sort") && x->next) { a = gen(x); b = gen(x->next); out(&C, "ari_site[depth]=%d;\nari_sort_by(%s,%s,less%d,%d);\n", l, a, b, less_fn(x->type->elem), l); return 0; }
    if (!strcmp(o,"sort")) { a = gen(x); Type *el = x->type->elem; out(&C, "ari_sort(%s,%d);\n", a, el == &ti ? 0 : el == &tf ? 1 : 2); return 0; }
    if (!strcmp(o,"reverse")) { a = gen(x); out(&C, "ari_reverse(%s);\n", a); return 0; }
    int nat = findnative(o);
    if (nat >= 0) { const Native *nv = &natives[nat]; char *w[8]; int k = 0;
      for (; x; x = x->next, k++) w[k] = conv(x, nv->args[k]=='f' ? &tf : x->type);
      r = nv->ret=='v' ? 0 : temp(e->type); if (r) out(&C, "%s=", r);
      out(&C, "ari_%s%s(", o, !strcmp(o,"join") ? "_list" : !strcmp(o,"find") ? "_text" : ""); for (int i = 0; i < k; i++) out(&C, "%s,", w[i]); out(&C, "%d);\n", l); return r; }
  }
  }
  return 0;
}
/* A loop whose only use of string s is `s ..= x` can collect the pieces and join them once.
   That is safe only if nothing can look at s before the loop ends. */
static int touches(Node *n, Sym *y, int *blocked) {   /* counts uses of y other than as an append target */
  int c = 0;
  for (; n; n = n->next) {
    if (n->op == S_RETURN || n->op == S_TRY || n->op == E_LAMBDA) *blocked = 1;
    if (y->global && n->op == E_CALL && (n->user > 0 || n->sym || n->decl || (!strcmp(n->s, "sort") && n->a && n->a->next))) *blocked = 1;
    if (n->op == S_ASSIGN && n->a->op == E_NAME && n->a->sym == y) {
      if (n->b->op == E_BIN && !strcmp(n->b->s, "..") && n->b->a == n->a) { c += touches(n->b->b, y, blocked); continue; }
      c++; }
    if (n->op == E_NAME && n->sym == y) c++;
    c += touches(n->a, y, blocked) + (n->op == S_ASSIGN && n->b->op == E_BIN && n->b->a == n->a ? touches(n->b->b, y, blocked) : touches(n->b, y, blocked))
       + touches(n->c, y, blocked) + (n->op == S_LET ? 0 : touches(n->d, y, blocked)); }
  return c;
}
static Sym *built[64]; static int bid[64], nbuilt;
static void find_appends(Node *n, Sym **out_, int *count) {
  for (; n; n = n->next) {
    if (n->op == S_ASSIGN && n->a->op == E_NAME && n->a->type == &ts && n->b->op == E_BIN && !strcmp(n->b->s, "..") && n->b->a == n->a) {
      int seen = 0; for (int i = 0; i < *count; i++) seen |= out_[i] == n->a->sym; if (!seen && *count < 16) out_[(*count)++] = n->a->sym; }
    if (n->op == S_IF) { find_appends(n->b, out_, count); find_appends(n->c, out_, count); }
    if (n->op == S_FOR || n->op == S_EACH || n->op == S_WHILE) find_appends(n->b, out_, count);
    if (n->op == S_MATCH) { for (Node *c = n->b; c; c = c->next) find_appends(c->b, out_, count); find_appends(n->c, out_, count); } }
}
static int open_builders(Node *loop) {
  Sym *c[16]; int n = 0, before = nbuilt;
  find_appends(loop->b, c, &n);
  for (int i = 0; i < n; i++) { int blocked = 0, done = 0; for (int j = 0; j < nbuilt; j++) done |= built[j] == c[i];
    int uses = touches(loop->b, c[i], &blocked) + (loop->op == S_WHILE ? touches(loop->a, c[i], &blocked) : 0);
    if (!c[i]->global && !c[i]->live) blocked = 1;   /* declared inside the loop, so nothing builds up */
    if (done || blocked || uses || nbuilt >= 64) continue;
    int k = ++ntmp; built[nbuilt] = c[i]; bid[nbuilt++] = k;
    out(&C, "Bld b%d={0};b%d.target=(const char*volatile*)&%s;sb_add(&b%d.s,%s);b%d.prev=ari_bld;ari_bld=&b%d;\n", k, k, var(c[i]), k, var(c[i]), k, k); }
  return before;
}
static void close_builders(int before) { while (nbuilt > before) { nbuilt--; out(&C, "%s=b%d.s.p;ari_bld=b%d.prev;\n", var(built[nbuilt]), bid[nbuilt], bid[nbuilt]); } }
static void body(Node *s);
static int contains_try(Node *n) {
  for (; n; n = n->next) if (n->op == S_TRY || contains_try(n->b) || contains_try(n->c) || (n->op == S_MATCH && contains_try(n->b))) return 1;
  return 0; }
static void body(Node *s) {
  for (; s; s = s->next) switch (s->op) {
    case S_LET: { char *v = conv(s->a, s->sym->type); s->sym->live = 1;
      if (s->sym->global) out(&C, "g%d=%s;\n", s->sym->id, v); else out(&C, "%s%s v%d=%s;\n", ctype(s->sym->type), vol(), s->sym->id, v); break; }
    case S_ASSIGN: { Node *l = s->a;
      if (l->op == E_NAME && s->b->op == E_BIN && !strcmp(s->b->s, "..") && s->b->a == l) { int j = 0; while (j < nbuilt && built[j] != l->sym) j++;
        if (j < nbuilt) { char *v = gen(s->b->b); out(&C, "sb_add(&b%d.s,%s);\n", bid[j], v); break; } }
      if (l->op != E_NAME && s->b->op == E_BIN && s->b->a == l) {   /* a[i] op= x : compute a and i only once */
        Node *base = l->a, *index = l->b, kept_a, kept_i; memset(&kept_a, 0, sizeof kept_a); memset(&kept_i, 0, sizeof kept_i);
        char *ta = gen(base), *ti_ = l->op == E_INDEX ? gen(index) : 0;
        kept_a.op = E_TEMP; kept_a.s = ta; kept_a.type = base->type; kept_a.line = base->line; l->a = &kept_a;
        if (ti_) { kept_i.op = E_TEMP; kept_i.s = ti_; kept_i.type = index->type; kept_i.line = index->line; l->b = &kept_i; }
        char *v = conv(s->b, l->type);
        if (l->op == E_FIELD) out(&C, "%s->m%d=%s;\n", ta, l->fn, v);
        else if (base->type->k == MAP) out(&C, "*(%s*)ari_put(%s,ARI_K(%s))=%s;\n", ctype(l->type), ta, ti_, v);
        else out(&C, "*(%s*)ari_at(%s,%s,%d)=%s;\n", ctype(l->type), ta, ti_, s->line, v);
        l->a = base; l->b = index; break; }
      if (l->op == E_NAME) { char *v = conv(s->b, l->type); out(&C, "%s=%s;\n", var(l->sym), v); }
      else if (l->op == E_FIELD) { char *a = gen(l->a), *v = conv(s->b, l->type); out(&C, "%s->m%d=%s;\n", a, l->fn, v); }
      else if (l->a->type->k == MAP) { char *a = gen(l->a), *i = gen(l->b), *v = conv(s->b, l->type); out(&C, "*(%s*)ari_put(%s,ARI_K(%s))=%s;\n", ctype(l->type), a, i, v); }
      else { char *a = gen(l->a), *i = gen(l->b), *v = conv(s->b, l->type); out(&C, "*(%s*)ari_at(%s,%s,%d)=%s;\n", ctype(l->type), a, i, s->line, v); }
      break; }
    case S_TRY: { int k = ++ntmp;
      out(&C, "{Try h%d;h%d.prev=ari_top;h%d.depth=depth;h%d.bld=ari_bld;ari_top=&h%d;\nif(!setjmp(h%d.j)){\n", k,k,k,k,k,k);
      tryids[trydepth++] = k; body(s->b); trydepth--;
      out(&C, "ari_top=h%d.prev;\n}else{\nari_top=h%d.prev;depth=h%d.depth;\nconst char*%s v%d=ari_err;\n", k,k,k, vol(), s->sym->id);
      body(s->c); out(&C, "}}\n"); break; }
    case S_MATCH: { char *m = gen(s->a); char *done = temp(&tb); out(&C, "%s=0;\n", done);
      Type *mt = s->a->type;
      for (Node *c = s->b; c; c = c->next) { char *hit = temp(&tb); out(&C, "%s=0;\n", hit);
        for (Node *v = c->a; v; v = v->next) {
          if (mt->k == ENUM) { out(&C, "%s|=%s%s==%d;\n", hit, m, mt->boxed ? "->tag" : "", v->fn); continue; }
          char *x = gen(v); if (mt == &ts) out(&C, "%s|=!strcmp(%s,%s);\n", hit, m, x); else out(&C, "%s|=%s==%s;\n", hit, m, x); }
        out(&C, "if(!%s&&%s){\n%s=1;\n", done, hit, done);
        if (mt->k == ENUM) { int k = 0; for (Node *x = c->a->a; x; x = x->next, k++) if (x->sym) out(&C, "%s%s v%d=%s->a%d_%d;\n", ctype(x->sym->type), vol(), x->sym->id, m, c->a->fn, k); }
        body(c->b); out(&C, "}\n"); }
      if (s->fn) { out(&C, "if(!%s){\n", done); body(s->c); out(&C, "}\n"); }
      break; }
    case S_IF: { char *c = gen(s->a); out(&C, "if(%s){\n", c); body(s->b); out(&C, "}else{\n"); body(s->c); out(&C, "}\n"); break; }
    case S_WHILE: { out(&C, "{"); int bb = open_builders(s); out(&C, "for(;;){\n"); char *c = gen(s->a); out(&C, "if(!%s)break;\n", c); int save = looptry; looptry = trydepth; body(s->b); looptry = save; out(&C, "}\n"); close_builders(bb); out(&C, "}\n"); break; }
    case S_FOR: { char *a = gen(s->a), *z = gen(s->c), *d = s->d ? gen(s->d) : "1"; int k = ++ntmp;
      out(&C, "{long long s%d=%s;if(!s%d)ari_fail(\"loop step is 0\",%d);\n", k, d, k, s->line);
      int bb = open_builders(s); out(&C, "for(long long i%d=%s,m%d=1;m%d&&(s%d>0?i%d<=%s:i%d>=%s);m%d=!(s%d>0?i%d>9223372036854775807LL-s%d:i%d<(-9223372036854775807LL-1)-s%d),i%d+=m%d?s%d:0){long long v%d=i%d;\n", k, a, k, k, k, k, z, k, z, k, k, k, k, k, k, k, k, k, s->sym->id, k);
      int save = looptry; looptry = trydepth; body(s->b); looptry = save; out(&C, "}\n"); close_builders(bb); out(&C, "}\n"); break; }
    case S_EACH: { char *a = gen(s->a); int k = ++ntmp; Type *c = s->a->type; out(&C, "{"); int bb = open_builders(s);
      if (c->k == MAP) { out(&C, "{List*l%d=ari_keys(%s);\nfor(long long i%d=1;i%d<=l%d->len;i%d++){%s%s v%d=*(%s*)ari_at(l%d,i%d,%d);\n", k, a, k, k, k, k, ctype(c->key), vol(), s->sym->id, ctype(c->key), k, k, s->line);
        out(&C, "if(ari_find(%s,ARI_K(v%d))<0)continue;\n", a, s->sym->id);
        if (s->c) out(&C, "%s%s v%d=*(%s*)ari_get(%s,ARI_K(v%d),%d);\n", ctype(c->elem), vol(), s->c->sym->id, ctype(c->elem), a, s->sym->id, s->line); }
      else { out(&C, "{for(long long i%d=1;i%d<=%s->len;i%d++){", k, k, a, k);
        if (s->c) out(&C, "long long v%d=i%d;%s%s v%d=*(%s*)ari_at(%s,i%d,%d);\n", s->sym->id, k, ctype(c->elem), vol(), s->c->sym->id, ctype(c->elem), a, k, s->line);
        else out(&C, "%s%s v%d=*(%s*)ari_at(%s,i%d,%d);\n", ctype(c->elem), vol(), s->sym->id, ctype(c->elem), a, k, s->line); }
      int save = looptry; looptry = trydepth; body(s->b); looptry = save; out(&C, "}}\n"); close_builders(bb); out(&C, "}\n"); break; }
    case S_RETURN: { char *v = s->a ? conv(s->a, fns[cur].ret) : 0; if (trydepth) out(&C, "ari_top=h%d.prev;\n", tryids[0]);
      if (v) out(&C, "depth--;return %s;\n", v); else out(&C, "depth--;return;\n"); break; }
    case S_BREAK: case S_CONTINUE: if (trydepth > looptry) out(&C, "ari_top=h%d.prev;\n", tryids[looptry]);
      out(&C, s->op == S_BREAK ? "break;\n" : "continue;\n"); break;
    case S_CHECK: { char *c = gen(s->a); out(&C, "if(!%s)ari_fail(\"check failed\",%d);\n", c, s->line); break; }
    case S_EXPR: gen(s->a); break;
  }
}

static const char *RUNTIME =
#include "runtime_str.h"
;

static const char *GFX =
#include "gfx_str.h"
;

static int has_callbacks;
static int c_value(Type *t) { return t == &ti || t == &tf || t == &tb || t == &ts || t == &tptr; }
static void declare_extern(int line, Node *top) {
  const char *header = toks[pos].kind == T_STR ? toks[pos++].s : 0; need("fn");
  if (nfn >= MAXF || nexterns >= MAXEXT) die(line, "too many functions");
  Fn *f = &fns[nfn]; Extern *x = &externs[nexterns];
  char *name = ident(); if (findfn(name) >= 0 || findstruct(name)) die(line, "'%s' is declared twice", name);
  const char *dot = strrchr(name, '.'); x->cname = dot ? dot + 1 : name; x->line = line; x->fn = nfn; x->header = header;
  f->name = name; f->line = line; f->ret = &tv; need("(");
  while (!eat(")")) { if (f->n >= 16) die(line, "too many parameters"); f->pn[f->n] = ident(); need(":");
    x->scoped[f->n] = is("scoped") && !strcmp(toks[pos+1].s, "fn"); pos += x->scoped[f->n];
    f->pt[f->n] = ptype();
    Type *t = f->pt[f->n];
    if (t->k == FUNC) { FnType *g = (FnType*)t;
      for (int i = 0; i < g->n; i++) if (!c_value(g->arg[i])) die(line, "a callback's parameters must be int, float, bool, string or ptr");
      if (g->ret != &tv && (!c_value(g->ret) || g->ret == &ts)) die(line, "a callback returns int, float, bool, ptr or nothing");
      has_callbacks = 1; }
    else if (t->k == LIST) { if (t->elem != &ti && t->elem != &tf && t->elem != &ts) die(line, "only [int], [float] and [string] lists can be passed to C"); }
    else if (!c_value(t)) die(line, "C functions take int, float, bool, string, ptr, [int], [float], [string] or fn(...)");
    x->pt[f->n] = t; f->n++; if (!is(")")) need(","); }
  if (eat("->")) f->ret = ptype();
  Type *r = f->ret; if (!(r == &tv || r == &ti || r == &tf || r == &tb || r == &ts || r == &tptr)) die(line, "C functions return int, float, bool, string, ptr or nothing");
  x->n = f->n; x->ret = r;
  if (header) {
    if (!*header || strspn(header, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./+-") != strlen(header)) die(line, "bad header name");
    size_t n = strlen(header);
    if (n > 2 && !strcmp(header + n - 2, ".c")) {   /* a C file of your own, found next to the .ari file */
      const char *from = files[line >> 20], *slash = strrchr(from, '/'); Buf full = {0};
      if (slash && header[0] != '/') out(&full, "%.*s", (int)(slash - from + 1), from); out(&full, "%s%s", slash || header[0] == '/' ? "" : "./", header);
      int i = 0; while (i < ncsources && strcmp(csources[i], full.s)) i++;
      if (is_std[line >> 20]) { full.s = (char*)header; i = 0; while (i < ncsources && strcmp(csources[i], header)) i++; }
      if (i == ncsources) { if (ncsources >= 128) die(line, "too many C files"); csource_std[ncsources] = is_std[line >> 20]; csources[ncsources++] = full.s; }
      x->header = 0; } }
  nexterns++; f->body = 0; f->at = 0; for (Node *s = top; s; s = s->next) f->at += s->op == S_LET; nfn++;
  fns[nfn-1].lambda = 0; fns[nfn-1].checked = 2;   /* 2 marks a C function: there is no body to check */
}
/* the C side is a separate file, so headers can't clash with the names in the program */
static const char *cabi(Type *t) { return t == &ti ? "long long" : t == &tf ? "double" : t == &tb ? "_Bool" : t == &ts ? "const char*" : t == &tptr ? "void*" : "void"; }
/* A list becomes two C parameters (data, count), and so does a function (pointer, data). */
static void c_params(Buf *o, Extern *x) {
  if (!x->n) out(o, "void");
  for (int p = 0; p < x->n; p++) { Type *t = x->pt[p]; out(o, p ? "," : "");
    if (t->k == FUNC) { FnType *f = (FnType*)t; out(o, "%s(*a%d)(void*", cabi(f->ret), p);
      for (int i = 0; i < f->n; i++) out(o, ",%s", cabi(f->arg[i])); out(o, "),void*a%dd", p); }
    else if (t->k == LIST) out(o, "%s a%d,long long a%dn", t->elem == &ti ? "long long*" : t->elem == &tf ? "double*" : "const char**", p, p);
    else out(o, "%s a%d", cabi(t), p); }
}
static void c_args(Buf *o, Extern *x) {
  for (int p = 0; p < x->n; p++) { out(o, "%sa%d", p ? "," : "", p);
    if (x->pt[p]->k == FUNC) out(o, ",a%dd", p); else if (x->pt[p]->k == LIST) out(o, ",a%dn", p); }
}
static Buf E;
static void emit_externs(void) {
  if (!nexterns) return;
  for (int i = 0; i < nexterns; i++) if (externs[i].header) { int seen = 0; for (int j = 0; j < i; j++) seen |= externs[j].header && !strcmp(externs[j].header, externs[i].header);
    if (!seen) out(&E, "#include <%s>\n", externs[i].header); }
  for (int i = 0; i < nexterns; i++) { Extern *x = &externs[i];
    if (!x->header) { out(&E, "extern %s %s(", cabi(x->ret), x->cname); c_params(&E, x); out(&E, ");\n"); }
    out(&E, "%s ariw%d(", cabi(x->ret), x->fn); c_params(&E, x);
    out(&E, "){%s%s(", x->ret == &tv ? "" : "return ", x->cname); c_args(&E, x); out(&E, ");}\n"); }
}
/* what C calls for a callback parameter: it runs the function value and stops any error there */
static void emit_trampolines(void) {
  static char made[MAXFT];
  for (int i = 0; i < nexterns; i++) for (int p = 0; p < externs[i].n; p++) { Type *t = externs[i].pt[p];
    if (t->k != FUNC || made[t->sid]) continue; made[t->sid] = 1;
    FnType *f = (FnType*)t; int v = f->ret == &tv;
    out(&C, "static %s ari_cb%d(void*data", cabi(f->ret), t->sid); for (int k = 0; k < f->n; k++) out(&C, ",%s a%d", cabi(f->arg[k]), k);
    out(&C, "){\nari_check_thread();if(ari_pending)return%s;\nClo*f=data;%s%s%sTry t;t.prev=ari_top;t.depth=depth;t.bld=ari_bld;ari_top=&t;\nif(!setjmp(t.j)){\n",
      v ? "" : " 0", v ? "" : "volatile ", v ? "" : cabi(f->ret), v ? "" : " r=0;");
    for (int k = 0; k < f->n; k++) if (f->arg[k] == &ts) out(&C, "if(!a%d)ari_fail(\"C passed no string to a callback\",0);a%d=ari_dup(a%d,strlen(a%d));\n", k, k, k, k);
    out(&C, "%s((%s(*)(Clo*", v ? "" : "r=", ctype(f->ret)); for (int k = 0; k < f->n; k++) out(&C, ",%s", ctype(f->arg[k]));
    out(&C, "))f->code)(f"); for (int k = 0; k < f->n; k++) out(&C, ",a%d", k);
    out(&C, ");\n}else{ari_pending_depth=depth;depth=t.depth;ari_pending=ari_err;ari_pending_line=ari_errline;}\nari_top=t.prev;%s}\n", v ? "" : "return r;"); }
}
/* the body of the Aristaeus function that stands for a C function */
static void emit_c_call(int k, Fn *f) {
  Extern *x = 0; for (int i = 0; i < nexterns; i++) if (externs[i].fn == k) x = &externs[i];
  out(&C, "{\n");
  for (int p = 0; p < x->n; p++) { Type *t = x->pt[p]; int v = f->params[p]->id;
    if (t->k != LIST) continue;
    if (t->elem == &ts) out(&C, "const char**l%d=ari_gc((v%d->len+1)*sizeof*l%d);if(v%d->len)memcpy(l%d,v%d->data,v%d->len*sizeof*l%d);long long n%d=v%d->len;\n", p, v, p, v, p, v, v, p, p, v);
    else out(&C, "%s*l%d=(void*)v%d->data;long long n%d=v%d->len;\n", cabi(t->elem), p, v, p, v); }
  if (f->ret != &tv) out(&C, "%s r=", cabi(f->ret));
  out(&C, "ariw%d(", k);
  for (int p = 0; p < x->n; p++) { Type *t = x->pt[p]; int v = f->params[p]->id; out(&C, p ? "," : "");
    if (t->k == FUNC) out(&C, x->scoped[p] ? "ari_cb%d,(void*)v%d" : "ari_cb%d,ari_keep_callback(v%d)", t->sid, v);
    else if (t->k == LIST) out(&C, "l%d,n%d", p, p);
    else out(&C, "v%d", v); }
  out(&C, ");\n");
  for (int p = 0; p < x->n; p++) { Type *t = x->pt[p];
    if (t->k == LIST) out(&C, "ARI_HOLD(l%d);\n", p); else if (t == &ts || t == &tptr || (t->k == FUNC && x->scoped[p])) out(&C, "ARI_HOLD(v%d);\n", f->params[p]->id); }
  if (has_callbacks) out(&C, "ari_raise_pending();\n");
  if (f->ret == &ts) out(&C, "if(!r)ari_fail(\"a C function returned no string\",%d);return ari_dup(r,strlen(r));\n", f->line);
  else if (f->ret != &tv) out(&C, "return r;\n");
  out(&C, "}\n");
}
static void compile(void) {
  Node head = {0}, *tail = &head;
  /* pass 1: parse; record every signature so call order doesn't matter */
  int *at = mem(sizeof(int) * MAXF);
  /* find every struct and enum first, so they can be used before they are declared */
  int parsed = ntok;
  for (int i = 0; i + 1 < parsed; i++) {
    int kind = toks[i].kind != T_NAME ? 0 : !strcmp(toks[i].s, "struct") ? STRUCT : !strcmp(toks[i].s, "enum") ? ENUM : 0;
    if (!kind) continue;
    int save = pos; pos = i + 1; char *name = ident();
    if (findstruct(name) || findgen(name) >= 0) die(toks[i].line, "'%s' is declared twice", name);
    Gen g = {0}; g.name = name; g.kind = kind;
    if (eat("<")) { do { if (g.ntp >= 4) die(LINE, "too many type names"); g.tp[g.ntp++] = ident(); } while (eat(",")); need(">"); }
    g.body = pos;
    for (int j = pos; kind == ENUM && j < parsed && strcmp(toks[j].s, "end"); j++) if (!strcmp(toks[j].s, "(")) g.boxed = 1;
    if (g.ntp) { if (ngen >= MAXGEN) die(toks[i].line, "too many generic types"); gens[ngen++] = g; } else newtype(kind, name, g.boxed);
    pos = save; }
  if (findgen("Option") < 0 && !findstruct("Option")) {   /* built in: enum Option<T> None, Some(T) end */
    Gen g = {0}; g.name = "Option"; g.kind = ENUM; g.ntp = 1; g.tp[0] = "T"; g.boxed = 1; g.body = ntok; gens[ngen++] = g;
    const char *body[] = {"None", ",", "Some", "(", "T", ")", "end"};
    for (int i = 0; i < 7; i++) addtok(i == 1 || i == 3 || i == 5 ? T_PUNCT : T_NAME, body[i], strlen(body[i]), 0);
    addtok(T_EOF, "end of file", 11, 0); }
  jmp_buf syntax; volatile int item = 0;
  if (setjmp(syntax)) {   /* skip to the next unindented fn, struct or enum and keep looking */
    nest = half = ntparams = 0; pos = item + 1;
    while (toks[pos].kind != T_EOF && !(toks[pos].bol && (is("fn") || is("struct") || is("enum")))) pos++; }
  recover = &syntax;
  while (toks[pos].kind != T_EOF) {
    int line = LINE; item = pos;
    nglobals_seen = 0; for (Node *s = head.next; s; s = s->next) nglobals_seen += s->op == S_LET;
    if (is("enum") || is("struct")) { int isenum = is("enum"); pos++; char *name = ident(); int g = findgen(name);
      if (g >= 0) { while (!is("end")) pos++; pos++; template_of(g); continue; }   /* reading the template checks its syntax */
      if (isenum) enum_body(findstruct(name)); else struct_body(findstruct(name)); continue; }
    if (is("link") && toks[pos+1].kind == T_STR) { pos++; const char *n = toks[pos++].s;
      if (!*n || *n == '-' || strspn(n, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.+-") != strlen(n)) die(line, "bad library name");
      int i = 0; while (i < nlibs && strcmp(libs[i], n)) i++; if (i == nlibs) { if (nlibs >= 128) die(line, "too many libraries"); libs[nlibs++] = (char*)n; } continue; }
    if (is("extern") && (toks[pos+1].kind == T_STR || !strcmp(toks[pos+1].s, "fn"))) { pos++; declare_extern(line, head.next); continue; }
    if (!eat("fn")) { tail = tail->next = stmt(); while (tail->next) tail = tail->next; continue; }
    if (nfn >= MAXF) die(line, "too many functions");
    Fn *f = &fns[nfn]; char *name = ident(); if (findstruct(name) || findgen(name) >= 0) die(line, "'%s' is already a type", name); if (findfn(name) >= 0) die(line, "function '%s' is declared twice", name);
    f->name = name; f->line = line; f->ret = &tv;
    if (eat("<")) { do { if (f->ntp >= 4) die(line, "too many type names"); Type *p = mem(sizeof *p); p->k = PARAM; p->name = ident(); p->sid = f->ntp; f->tp[f->ntp++] = p; tpn[ntparams] = p->name; tpt[ntparams++] = p; } while (eat(",")); need(">"); }
    need("(");
    while (!eat(")")) { if (f->n >= 16) die(line, "too many parameters"); f->pn[f->n] = ident(); need(":"); f->pt[f->n++] = ptype(); if (!is(")")) need(","); }
    if (eat("->")) f->ret = ptype();
    f->body = block(); need("end");
    ntparams = 0; fns[nfn++].at = nglobals_seen;
  }
  recover = 0; if (nerrors) exit(1);
  for (int i = 0; i < nlambda; i++) { Lambda *l = &lambdas[i]; if (nfn >= MAXF) die(l->line, "too many functions");
    Fn *f = &fns[nfn]; f->name = "(anonymous)"; f->line = l->line; f->n = l->n; f->ret = l->ret; f->body = l->body; f->at = l->at;
    for (int k = 0; k < l->n; k++) { f->pn[k] = l->pn[k]; f->pt[k] = l->pt[k]; }
    f->lambda = 1;
    Node *ref = l->ref; ref->d = node(0, l->line); ref->d->fn = nfn++; }
  /* pass 2: check top level, then each function with the globals declared above it */
  jmp_buf top; recover = &top; if (setjmp(top)) exit(1);
  stmts(head.next);
  Sym *globals = scope;
  for (cur = 0; cur < nfn; cur++) {
    Fn *f = &fns[cur]; if (f->ntp || f->lambda || f->checked == 2) { if (f->checked == 2) { depth = 1; for (int i = 0; i < f->n; i++) f->params[i] = declare(f->pn[i], f->pt[i], 0, f->line); scope = globals; } continue; } scope = globals; while (scope && scope->id >= f->at) scope = scope->next;
    depth = 1; for (int i = 0; i < f->n; i++) f->params[i] = declare(f->pn[i], f->pt[i], 0, f->line);
    stmts(f->body);
    jmp_buf missing; if (setjmp(missing)) { recover = &top; continue; } recover = &missing;
    if (f->ret != &tv && !returns(f->body)) die(f->line, "function '%s' can finish without returning %s", f->name, tname(f->ret));
    recover = &top;
  }
  recover = 0; if (nerrors) exit(1);
  /* a function must not run before the globals it reads exist */
  for (int changed = 1; changed; ) { changed = 0;
    for (int i = 0; i < nfn; i++) for (int c = 0; c < fns[i].ncalls; c++) { Fn *t = &fns[fns[i].calls[c]];
      for (int w = 0; w < GW; w++) if (t->uses[w] & ~fns[i].uses[w]) { fns[i].uses[w] |= t->uses[w]; changed = 1; } } }
  for (Site *s = sites; s; s = s->next) for (int g = s->ready; g < nglobal; g++)
    if (fns[s->fn].uses[g / 64] >> (g % 64) & 1) die(s->line, "'%s' is called before a global it uses is declared", fns[s->fn].name);
  /* pass 3: emit */
  out(&C, "static const char*ari_files[]={"); for (int i = 0; i < nfiles; i++) { cstr(&C, files[i]); out(&C, ","); } out(&C, "};\n");
  out(&C, "%s", RUNTIME);
  if (uses_gfx) out(&C, "%s", GFX);
  for (int i = 0; i < nstruct; i++) if (structs[i]->k == STRUCT || structs[i]->boxed) out(&C, "struct S%d;\n", i);
  for (int i = 0; i < nstruct; i++) if (structs[i]->k == ENUM) { out(&C, "static const char*const enum%d[]={", i); for (int k = 0; k < structs[i]->nf; k++) out(&C, "\"%s\",", structs[i]->field[k]); out(&C, "};\n"); }
  for (int i = 0; i < nft; i++) if (!generic(&fts[i]->t)) out(&C, "typedef Clo*F%d;\n", i);
  for (int i = 0; i < nstruct; i++) if (structs[i]->boxed && !generic(structs[i])) { out(&C, "struct S%d{int tag;", i);
    for (int v = 0; v < structs[i]->nf; v++) for (int k = 0; k < structs[i]->vn[v]; k++) out(&C, "%s a%d_%d;", ctype(structs[i]->vt[v][k]), v, k); out(&C, "};\n"); }
  for (int i = 0; i < nstruct; i++) if (structs[i]->k == STRUCT && !generic(structs[i])) { out(&C, "struct S%d{", i);
    for (int k = 0; k < structs[i]->nf; k++) out(&C, "%s m%d;", ctype(structs[i]->ft[k]), k); out(&C, "};\n"); }
  for (Sym *y = globals; y; y = y->next) out(&C, "static %s g%d;\n", ctype(y->type), y->id);
  for (int i = 0; i < nfn; i++) { Fn *f = &fns[i];
    if (f->lambda && f->checked) { out(&C, "struct E%d{void*code;", i); for (int k = 0; k < f->ncap; k++) out(&C, "%s c%d;", ctype(f->caps[k]->type), k); out(&C, "};\n"); }
    if (f->asvalue) out(&C, "static const Clo fv%d;\n", i); }
  for (int i = 0; i < nexterns; i++) { Extern *x = &externs[i]; out(&C, "%s ariw%d(", cabi(x->ret), x->fn); c_params(&C, x); out(&C, ");\n"); }
  emit_externs();
  emit_trampolines();
  size_t mark = C.n;
  for (int i = 0; i <= 2 * nfn - 1; i++) {
    int k = i % nfn; Fn *f = &fns[k]; int def = i >= nfn; if (f->ntp || (f->lambda && !f->checked)) continue;
    out(&C, "static %s f%d(", ctype(f->ret), k);
    if (f->lambda) out(&C, "Clo*self%s", f->n ? "," : "");
    for (int p = 0; p < f->n; p++) out(&C, "%s%s v%d", p?",":"", ctype(f->pt[p]), f->params[p]->id);
    out(&C, f->n || f->lambda ? ")" : "void)");
    if (!def) { out(&C, ";\n"); continue; }
    cur = k;
    if (f->checked == 2) { emit_c_call(k, f); continue; }
    out(&C, "{\nif(++depth>50000)ari_fail(\"recursion too deep\",%d);\n", f->line);
    has_try = contains_try(f->body);
    for (int c = 0; c < f->ncap; c++) { out(&C, "%s%s v%d=((struct E%d*)self)->c%d;\n", ctype(f->caps[c]->type), vol(), f->caps[c]->id, k, c); f->caps[c]->live = 0; }
    body(f->body);
    out(&C, f->ret == &tv ? "depth--;\n}\n" : "__builtin_unreachable();\n}\n");
  }
  cur = -1;
  for (int i = 0; i < nfn; i++) if (fns[i].asvalue) { Fn *f = &fns[i];
    out(&C, "static %s w%d(Clo*self", ctype(f->ret), i); for (int p = 0; p < f->n; p++) out(&C, ",%s a%d", ctype(f->pt[p]), p);
    out(&C, "){(void)self;%sf%d(", f->ret == &tv ? "" : "return ", i); for (int p = 0; p < f->n; p++) out(&C, "%sa%d", p?",":"", p);
    out(&C, ");}\nstatic const Clo fv%d={(void*)w%d};\n", i, i); }
  out(&C, "static void ari_roots(void){\nari_mark((uintptr_t)ari_err);\n");
  for (Sym *y = globals; y; y = y->next) if (y->type->k >= STR) out(&C, "ari_mark((uintptr_t)g%d);\n", y->id);
  out(&C, "}\n__attribute__((noinline)) static void ari_main(void){\n"); has_try = contains_try(head.next); body(head.next);
  out(&C, "}\nint main(int argc,char**argv){ari_argc=argc;ari_argv=argv;ari_bottom=(char*)__builtin_frame_address(0);ari_stress=getenv(\"ARIS_GC_STRESS\")!=0;ari_on_main=1;ari_main();return 0;}\n");
  Buf all = {0}; out(&all, "%.*s%s%s%s", (int)mark, C.s, HP.s ? HP.s : "", H.s ? H.s : "", C.s + mark); C = all;
}

