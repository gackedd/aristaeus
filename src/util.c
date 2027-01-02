/* Aristaeus compiler: lex -> parse -> type check -> C -> native.
   Build:  cc -O2 aristaeus.c -o aris  */
#include <stdint.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>

static const char *path; static int json;
#define MAXFILES 1024
static char *files[MAXFILES]; static int nfiles;
static char is_std[MAXFILES];   /* built into aris, from lib/ */
static const struct { const char *name, *text; } stdfiles[] = {
#include "std_str.h"
};
static const char *std_text(const char *name) { for (int i = 0; i < (int)(sizeof stdfiles / sizeof *stdfiles); i++) if (!strcmp(name, stdfiles[i].name)) return stdfiles[i].text; return 0; }
static void jstr(const char *s) { putchar('"'); for (; *s; s++) { if (*s=='"'||*s=='\\') putchar('\\');
  if ((unsigned char)*s < 32) printf("\\u%04x", *s); else putchar(*s); } putchar('"'); }
/* The checker sets `recover` around each statement, so one mistake does not hide the rest. */
static jmp_buf *recover; static int nerrors;
#define MAXERRORS 20
static void die(int line, const char *fmt, ...) {
  char m[512]; va_list ap; va_start(ap, fmt); vsnprintf(m, sizeof m, fmt, ap); va_end(ap);
  const char *shown_path = path; if (line && nfiles) { path = files[line >> 20]; line &= 0xFFFFF; }
  if (json) { printf("{\"file\":"); jstr(path); printf(",\"line\":%d,\"error\":", line); jstr(m); puts("}"); }
  else fprintf(stderr, "%s:%d: error: %s\n", path, line, m);
  path = shown_path;
  if (recover && ++nerrors < MAXERRORS) longjmp(*recover, 1);
  if (recover && !json) fprintf(stderr, "stopped after %d errors\n", MAXERRORS);
  exit(1);
}
static void *mem(size_t n) { void *p = calloc(1, n ? n : 1); if (!p) die(0, "out of memory"); return p; }
typedef struct { char *s; size_t n, cap; } Buf;
static void out(Buf *b, const char *fmt, ...) {
  va_list ap; va_start(ap, fmt); int n = vsnprintf(0, 0, fmt, ap); va_end(ap);
  if (b->n + n + 1 > b->cap) { b->cap = (b->n + n + 1) * 2; b->s = realloc(b->s, b->cap); if (!b->s) die(0, "out of memory"); }
  va_start(ap, fmt); vsnprintf(b->s + b->n, n + 1, fmt, ap); va_end(ap); b->n += n;
}

/* ---------- built-ins implemented in the runtime: add one row here plus its C function ----------
   args and result: i=int f=float s=string b=bool v=nothing */
typedef struct { const char *name, *args; char ret; int gfx; } Native;
static const Native natives[] = {
  {"split","ss",'L',0}, {"join","Ls",'s',0}, {"trim","s",'s',0}, {"upper","s",'s',0}, {"lower","s",'s',0},
  {"find","ss",'i',0}, {"replace","sss",'s',0}, {"substring","sii",'s',0}, {"starts_with","ss",'b',0}, {"ends_with","ss",'b',0},
  {"sin","f",'f',0}, {"cos","f",'f',0}, {"atan2","ff",'f',0}, {"pow","ff",'f',0}, {"floor","f",'i',0}, {"ceil","f",'i',0}, {"round","f",'i',0},
  {"args","",'L',0}, {"env","s",'s',0}, {"exit","i",'v',0},
  {"error","s",'v',0}, {"is_null","p",'b',0}, {"null_ptr","",'p',0}, {"net_host_public","i",'v',0}, {"ord","s",'i',0}, {"chr","i",'s',0}, {"list_dir","s",'L',0}, {"read_bytes","s",'I',0}, {"write_bytes","sI",'v',0}, {"input_ready","",'b',0},
  {"mouse_right","",'b',1}, {"mouse_clicked","",'b',1}, {"mouse_wheel","",'f',1}, {"text_font","ssffis",'v',1}, {"lerp","fff",'f',0}, {"float_text","f",'s',0}, {"parse_int","si",'i',0}, {"parse_float","sf",'f',0}, {"rgb","iii",'s',0},
  {"line","ffffs",'v',1}, {"text_width","si",'i',1}, {"line3d","ffffffs",'v',1}, {"cylinder","ffffffs",'v',1}, {"model","sfffff",'v',1}, {"random","ii",'i',0}, {"secure_random","ii",'i',0},
  {"wait","f",'v',0}, {"clock_seconds","",'f',0},
  {"window","iis",'v',1}, {"running","",'b',1}, {"begin_frame","s",'v',1}, {"end_frame","",'v',1}, {"frame_time","",'f',1},
  {"sprite","siiiffff",'v',1},
  {"begin_3d","ffffff",'v',1}, {"end_3d","",'v',1}, {"cube","ffffffs",'v',1}, {"sphere","ffffs",'v',1}, {"grid","if",'v',1},
  {"net_host","i",'v',0}, {"net_join","si",'b',0}, {"net_connected","",'b',0}, {"net_send","s",'v',0}, {"net_receive","",'s',0},
  {"rect","ffffs",'v',1}, {"circle","fffs",'v',1}, {"text","sffis",'v',1}, {"image","sff",'v',1}, {"play_sound","s",'v',1},
  {"key_down","s",'b',1}, {"key_pressed","s",'b',1}, {"mouse_x","",'i',1}, {"mouse_y","",'i',1}, {"mouse_down","",'b',1},
};
static int uses_gfx;
static int findnative(const char *s) { for (int i = 0; i < (int)(sizeof natives / sizeof *natives); i++) if (!strcmp(s, natives[i].name)) return i; return -1; }

/* ---------- types ---------- */
typedef struct Type Type;
struct Type { int k; Type *elem, *list, *map; char *name, *cname; int sid, nf; char *field[128]; Type *ft[128]; int tuple; Type *key, *imap; int boxed, base, ntargs; Type *targs[4]; Type **vt[128]; int vn[128]; };
enum { VOID, INT, FLOAT, BOOL, STR, LIST, STRUCT, MAP, ENUM, FUNC, PARAM, PTR };
#define MAXS 8192
static Type *structs[MAXS]; static int nstruct;
typedef struct { char *name; int kind, ntp, body, boxed; char *tp[4]; } Gen;   /* struct Name<T> or enum Name<T> */
#define MAXGEN 1024
static Gen gens[MAXGEN]; static int ngen;
static int findgen(const char *s) { for (int i = 0; i < ngen; i++) if (!strcmp(gens[i].name, s)) return i; return -1; }
static Type *findstruct(const char *s) { for (int i = 0; i < nstruct; i++) if (!strcmp(structs[i]->name, s)) return structs[i]; return 0; }
static Type poison={VOID,0,0}; static Type tv={VOID,0,0}, ti={INT,0,0}, tf={FLOAT,0,0}, tb={BOOL,0,0}, ts={STR,0,0};
/* what the program asks of C: headers, functions, libraries and extra source files */
#define MAXEXT 2048
typedef struct { int fn, n, line; const char *cname, *header; Type *pt[32], *ret; char scoped[32]; } Extern;
static Extern externs[MAXEXT]; static int nexterns;
static char *libs[128], *csources[128]; static int nlibs, ncsources; static char csource_std[128];
static Type tptr={PTR,0,0};
static Type *listof(Type *e) { if (!e->list) { e->list = mem(sizeof(Type)); e->list->k = LIST; e->list->elem = e; } return e->list; }
static Type *mapof(Type *key, Type *e) { Type **slot = key->k == INT ? &e->imap : &e->map;
  if (!*slot) { *slot = mem(sizeof(Type)); (*slot)->k = MAP; (*slot)->elem = e; (*slot)->key = key; } return *slot; }
typedef struct { Type t; int n; Type *arg[16], *ret; } FnType;
#define MAXFT 8192
static FnType *fts[MAXFT]; static int nft;
static const char *tname(Type *t);
static Type *tupletype(int n, Type **e) {   /* an unnamed struct, shared by equal element types */
  for (int i = 0; i < nstruct; i++) if (structs[i]->tuple && structs[i]->nf == n && !memcmp(structs[i]->ft, e, n * sizeof *e)) return structs[i];
  if (nstruct >= MAXS) die(0, "too many types");
  Type *u = mem(sizeof *u); u->k = STRUCT; u->tuple = 1; u->sid = nstruct; u->nf = n; memcpy(u->ft, e, n * sizeof *e);
  for (int i = 0; i < n; i++) { u->field[i] = mem(8); snprintf(u->field[i], 8, "#%d", i + 1); }
  u->cname = mem(32); snprintf(u->cname, 32, "struct S%d*", nstruct);
  Buf b = {0}; out(&b, "("); for (int i = 0; i < n; i++) out(&b, "%s%s", i ? ", " : "", tname(e[i])); out(&b, ")"); u->name = b.s;
  return structs[nstruct++] = u; }
static Type *fntype(int n, Type **arg, Type *ret) {   /* interned, so equal types are the same pointer */
  for (int i = 0; i < nft; i++) if (fts[i]->n == n && fts[i]->ret == ret && !memcmp(fts[i]->arg, arg, n * sizeof *arg)) return &fts[i]->t;
  if (nft >= MAXFT) die(0, "too many function types");
  FnType *f = mem(sizeof *f); f->t.k = FUNC; f->t.sid = nft; f->n = n; f->ret = ret; memcpy(f->arg, arg, n * sizeof *arg);
  f->t.cname = mem(16); snprintf(f->t.cname, 16, "F%d", nft); fts[nft++] = f; return &f->t; }
static int generic(Type *t) { if (t->k == PARAM) return 1;
  if ((t->k == STRUCT || t->k == ENUM) && t->base) { for (int i = 0; i < t->ntargs; i++) if (generic(t->targs[i])) return 1; return 0; }
  if (t->k == STRUCT && t->tuple) { for (int i = 0; i < t->nf; i++) if (generic(t->ft[i])) return 1; return 0; } if (t->k == LIST || t->k == MAP) return generic(t->elem);
  if (t->k == FUNC) { FnType *f = (FnType*)t; for (int i = 0; i < f->n; i++) if (generic(f->arg[i])) return 1; return generic(f->ret); } return 0; }
static const char *tname(Type *t) {
  static const char *n[] = {"nothing","int","float","bool","string","","[]"};
  if (t->k == PTR) return "ptr";
  if (t->k == STRUCT || t->k == ENUM || t->k == PARAM) return t->name;
  if (t->k == FUNC) { FnType *f = (FnType*)t; Buf b = {0}; out(&b, "fn(");
    for (int i = 0; i < f->n; i++) out(&b, "%s%s", i ? ", " : "", tname(f->arg[i]));
    out(&b, ")"); if (f->ret->k != VOID) out(&b, " -> %s", tname(f->ret)); return b.s; }
  if (t->k == MAP) { char *m = mem(strlen(tname(t->elem)) + 16); sprintf(m, "{%s: %s}", tname(t->key), tname(t->elem)); return m; }
  if (t->k != LIST) return n[t->k];
  char *s = mem(strlen(tname(t->elem)) + 3); sprintf(s, "[%s]", tname(t->elem)); return s;
}
static const char *ctype(Type *t) {
  static const char *n[] = {"void","long long","double","_Bool","const char*","List*","List*"};
  return t->k == PTR ? "void*" : t->k == ENUM ? (t->boxed ? t->cname : "int") : t->k == FUNC ? t->cname : t->k == MAP ? "Map*" : t->k == STRUCT ? t->cname : n[t->k];
}

