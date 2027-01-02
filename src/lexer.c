/* ---------- lexer ---------- */
typedef struct { int kind, line; char *s; int bol; } Tok;
enum { T_EOF, T_INT, T_FLOAT, T_STR, T_NAME, T_PUNCT };
static Tok *toks; static int ntok, pos;
static int at_bol;
static void addtok(int kind, const char *s, size_t n, int line) {
  static int cap; if (ntok == cap) { cap = cap ? cap * 2 : 256; toks = realloc(toks, cap * sizeof *toks); }
  char *c = mem(n + 1); memcpy(c, s, n); toks[ntok].kind = kind; toks[ntok].s = c; toks[ntok].bol = at_bol; toks[ntok++].line = line;
}
static char *slurp(const char *name, int at) {
  FILE *f = fopen(name, "rb"); if (!f) die(at, "can't open '%s'", name);
  Buf src = {0}; out(&src, "%s", ""); int ch;
  while ((ch = fgetc(f)) != EOF) { if (!ch) die(at, "'%s' contains a zero byte", name); out(&src, "%c", ch); }
  fclose(f); return src.s;
}
static char **modsyms; static int nmodsyms;   /* "alias.name" for every aliased declaration */
static int has_sym(const char *s) { for (int i = 0; i < nmodsyms; i++) if (!strcmp(modsyms[i], s)) return 1; return 0; }
static char *dotted(const char *a, const char *b) { Buf x = {0}; out(&x, "%s.%s", a, b); return x.s; }
/* give every top-level name in one file's tokens the prefix "alias." */
static void namespace(int from, int file, const char *alias) {
  char **own = mem((ntok - from + 1) * sizeof *own); int n = 0;
  #define MINE(i) ((toks[i].line >> 20) == file)
  #define TOK(i, w) (toks[i].kind != T_STR && !strcmp(toks[i].s, w))
  for (int i = from; i + 1 < ntok; i++) { if (!MINE(i) || toks[i+1].kind != T_NAME) continue;
    int global = toks[i].bol && (TOK(i,"let") || TOK(i,"var"));
    if (global || TOK(i,"fn") || TOK(i,"struct") || TOK(i,"enum")) { own[n++] = toks[i+1].s;
      for (int j = i + 2; global && j + 1 < ntok && TOK(j,","); j += 2) own[n++] = toks[j+1].s; } }
  modsyms = realloc(modsyms, (nmodsyms + n + 1) * sizeof *modsyms);
  for (int i = 0; i < n; i++) modsyms[nmodsyms++] = dotted(alias, own[i]);
  int in_struct = 0, in_enum = 0, parens = 0;   /* inside an enum, only names in (...) are types */
  for (int i = from; i < ntok; i++) { if (!MINE(i)) continue;
    if (TOK(i,"struct")) in_struct = 1; if (TOK(i,"enum")) in_enum = 1;
    if (TOK(i,"end")) { in_struct = in_enum = 0; continue; }
    if (in_enum) parens += TOK(i,"(") - TOK(i,")");
    if (toks[i].kind != T_NAME) continue;
    int dot = i > from && TOK(i-1,"."), called = i + 1 < ntok && TOK(i+1,"(");
    if ((in_struct && i + 1 < ntok && TOK(i+1,":")) || (dot && !called)) continue;
    if (in_enum && !parens && !(i > from && TOK(i-1,"enum"))) continue;
    for (int k = 0; k < n; k++) if (!strcmp(own[k], toks[i].s)) { toks[i].s = dotted(alias, own[k]); break; } }
  #undef MINE
  #undef TOK
}
/* turn the three tokens alias . name into one name */
static void join_modules(void) {
  int w = 0;
  for (int i = 0; i < ntok; i++) { toks[w] = toks[i];
    if (i + 2 < ntok && toks[i].kind == T_NAME && toks[i+1].kind == T_PUNCT && !strcmp(toks[i+1].s, ".") && toks[i+2].kind == T_NAME) {
      char *q = dotted(toks[i].s, toks[i+2].s); if (has_sym(q)) { toks[w].s = q; i += 2; } }
    w++; }
  ntok = w;
}
static void lex(const char *name, int at, const char *alias, int std) {
  const char *text = std ? std_text(name + 4) : 0;   /* name is "std/xxx.ari" */
  if (std && !text) die(at, "there is no %s (see docs/STDLIB.md for the libraries)", name);
  char *real = std ? dotted("std:", name) : realpath(name, 0); if (!real) die(at, "can't open '%s'", name);
  static char *seen[MAXFILES];
  char *key = alias ? dotted(real, alias) : real;
  for (int i = 0; i < nfiles; i++) if (!strcmp(seen[i], key)) return;   /* each file is imported once per name */
  if (nfiles >= MAXFILES) die(at, "too many files");
  const char *p = std ? text : slurp(name, at);
  int id = nfiles++, first = ntok; seen[id] = key; is_std[id] = std; files[id] = strcpy(mem(strlen(name) + 1), name);
  int line = (id << 20) + 1;
  int interp = 0, braces = 0;   /* inside `text {expr} text` */
  const char *start = p;
  while (*p) {
    const char *s = p; at_bol = p == start || p[-1] == '\n';
    if (*p == '`' || (interp && *p == '}' && !braces)) {
      int opening = *p == '`'; if (opening && interp) die(line, "backtick strings can't be nested");
      if (opening) addtok(T_PUNCT, "(", 1, line); else { addtok(T_PUNCT, ")", 1, line); addtok(T_PUNCT, "..", 2, line); }
      Buf b = {0}; out(&b, "%s", ""); p++;
      while (*p != '`' && *p != '{') {
        if (!*p || *p=='\n') die(line, "unterminated string");
        char c = *p++;
        if (c == '\\') { char e = *p++;
          if (e=='n') c='\n'; else if (e=='t') c='\t'; else if (e=='r') c='\r';
          else if (e=='`' || e=='{' || e=='}' || e=='\\' || e=='"') c=e; else die(line, "unknown escape in string"); }
        out(&b, "%c", c);
      }
      addtok(T_STR, b.s, b.n, line);
      if (*p++ == '{') { interp = 1; addtok(T_PUNCT, "..", 2, line); addtok(T_NAME, "$str", 4, line); addtok(T_PUNCT, "(", 1, line); }
      else { interp = 0; addtok(T_PUNCT, ")", 1, line); }
      continue;
    }
    if (interp && (*p == '\n' || (p[0]=='-' && p[1]=='-'))) die(line, "missing '}' in string");
    if (interp && *p == '{') braces++; else if (interp && *p == '}') braces--;
    if (*p == '\n') { line++; p++; }
    else if (isspace((unsigned char)*p)) p++;
    else if (!strncmp(p, "--[[", 4)) { const char *e = strstr(p + 4, "]]"); if (!e) die(line, "block comment is never closed");
      for (; p < e; p++) if (*p == '\n') line++; p += 2; }
    else if (p[0]=='-' && p[1]=='-') { while (*p && *p != '\n') p++; }
    else if (isdigit((unsigned char)*p)) {   /* 42  1_000  0xFF  2.5  1e6 */
      int k = T_INT; Buf n = {0}; out(&n, "%s", "");
      if (p[0]=='0' && (p[1]=='x' || p[1]=='X')) { unsigned long long v = 0; int d = 0; p += 2;
        for (; isxdigit((unsigned char)*p) || *p=='_'; p++) { if (*p=='_') continue; if (v >> 59) die(line, "hex number is too big");
          v = v * 16 + (isdigit((unsigned char)*p) ? *p - '0' : (tolower((unsigned char)*p) - 'a') + 10); d++; }
        if (!d) die(line, "bad number"); out(&n, "%llu", v); }
      else { while (isdigit((unsigned char)*p) || (*p=='_' && isdigit((unsigned char)p[1]))) { if (*p!='_') out(&n, "%c", *p); p++; }
        if (*p=='.' && isdigit((unsigned char)p[1])) { k = T_FLOAT; out(&n, "%c", *p++); while (isdigit((unsigned char)*p)) out(&n, "%c", *p++); }
        if ((*p=='e' || *p=='E') && (isdigit((unsigned char)p[1]) || ((p[1]=='+'||p[1]=='-') && isdigit((unsigned char)p[2])))) {
          k = T_FLOAT; out(&n, "%c", *p++); out(&n, "%c", *p++); while (isdigit((unsigned char)*p)) out(&n, "%c", *p++); } }
      if (isalpha((unsigned char)*p) || *p=='_') die(line, "bad number");
      addtok(k, n.s, n.n, line);
    } else if (isalpha((unsigned char)*p) || *p=='_') {
      while (isalnum((unsigned char)*p) || *p=='_') p++;
      addtok(T_NAME, s, p - s, line);
    } else if (*p == '"') {          /* decode escapes here */
      Buf b = {0}; out(&b, "%s", ""); p++;
      while (*p != '"') {
        if (!*p || *p=='\n') die(line, "unterminated string");
        char c = *p++;
        if (c == '\\') { char e = *p++;
          if (e=='n') c='\n'; else if (e=='t') c='\t'; else if (e=='r') c='\r';
          else if (e=='"' || e=='\\') c=e; else die(line, "unknown escape in string (use \\n \\t \\r \\\" \\\\)"); }
        out(&b, "%c", c);
      }
      p++;
      if (ntok && toks[ntok-1].kind == T_NAME && !strcmp(toks[ntok-1].s, "import") && toks[ntok-1].line == line) {
        ntok--; const char *as = 0, *q = p; while (*q == ' ' || *q == '\t') q++;
        if (!strncmp(q, "as ", 3)) { q += 3; while (*q == ' ') q++; const char *st = q; while (isalnum((unsigned char)*q) || *q == '_') q++;
          if (q == st) die(line, "expected a name after 'as'"); char *n = mem(q - st + 1); memcpy(n, st, q - st); as = n; p = q; }
        Buf full = {0}; const char *slash = strrchr(name, '/');
        int from_std = !strncmp(b.s, "std/", 4) || (std && b.s[0] != '/' && strncmp(b.s, "pkg/", 4));
        if (from_std) out(&full, "%s%s", strncmp(b.s, "std/", 4) ? "std/" : "", b.s);
        else if (!strncmp(b.s, "pkg/", 4)) out(&full, "aris_packages/%s/lib.ari", b.s + 4);   /* looked up from the project folder */
        else { if (slash && b.s[0] != '/') out(&full, "%.*s", (int)(slash - name + 1), name); out(&full, "%s", b.s); }
        lex(full.s, line, as, from_std);
      } else addtok(T_STR, b.s, b.n, line);
    } else {
      static const char *two[] = {"..=","+=","-=","*=","/=","->","==","~=","<=",">=","//","..","<<",">>"};
      int n = 0; for (int i = 0; i < 14 && !n; i++) if (!strncmp(p, two[i], strlen(two[i]))) n = strlen(two[i]);
      if (!n && strchr("+-*/%<>=(),:[]{}.^&|~", *p)) n = 1;
      if (!n) die(line, "unexpected character '%c'", *p);
      addtok(T_PUNCT, p, n, line); p += n;
    }
  }
  if (alias) namespace(first, id, alias);
}

