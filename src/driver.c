static int spawn(char *const argv[]) {
  pid_t p = fork(); if (p < 0) die(0, "can't start a process");
  if (!p) { execvp(argv[0], argv); perror(argv[0]); _exit(127); }
  int s; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 128;
}
int main(int argc, char **argv) {
  const char *cmd = 0, *o = 0; char *rest[64] = {0}; int nrest = 0;
  if (argc == 2 && !strcmp(argv[1], "version")) { puts("Aristaeus 0.14.0"); return 0; }
  if (argc == 3 && !strcmp(argv[1], "new")) return new_project(argv[2]);
  if (argc == 2 && !strcmp(argv[1], "install")) return install();
  if (argc == 2 && !strcmp(argv[1], "update")) return update();
  if ((argc == 4 || argc == 5) && !strcmp(argv[1], "add")) return add(argv[2], argv[3], argc == 5 ? argv[4] : 0);
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--json")) json = 1; else if (!strcmp(argv[i], "-o") && i+1 < argc) o = argv[++i];
    else if (!cmd) cmd = argv[i]; else if (!path) path = argv[i];
    else if (nrest < 62) rest[++nrest] = argv[i];
  }
  if (!cmd || !path || (strcmp(cmd,"run") && strcmp(cmd,"build") && strcmp(cmd,"check"))) {
    fputs("usage: aris run|build|check file.ari [-o name] [--json]\n       aris new NAME | add NAME GIT_URL [TAG] | install | update | version\n", stderr); return 2; }
  lex(path, 0, 0, 0); addtok(T_EOF, "end of file", 11, toks && ntok ? toks[ntok-1].line : 1); join_modules(); compile();
  if (!strcmp(cmd, "check")) { if (json) puts("{\"ok\":true}"); return 0; }
  char dir[] = "/tmp/arisXXXXXX", cfile[64], exe[64]; if (!mkdtemp(dir)) die(0, "can't make a temp folder");
  snprintf(cfile, 64, "%s/out.c", dir); snprintf(exe, 64, "%s/out", dir);
  FILE *c = fopen(cfile, "w"); if (!c) die(0, "can't write temp file"); fputs(C.s, c); fclose(c);
  int build = !strcmp(cmd, "build"); const char *target = build ? (o ? o : "a.out") : exe;
  char *cc = getenv("CC"); if (!cc) cc = "cc";
  char efile[64], eobj[64]; snprintf(efile, 64, "%s/ext.c", dir); snprintf(eobj, 64, "%s/ext.o", dir);
  int r = 0;
  /* the C files of built-in libraries are written out next to the generated code */
  char *written[128];
  for (int i = 0; i < ncsources; i++) { written[i] = 0; if (!csource_std[i]) continue;
    const char *text = std_text(csources[i]); if (!text) die(0, "there is no std/%s", csources[i]);
    Buf b = {0}; out(&b, "%s/%s", dir, csources[i]); FILE *s = fopen(b.s, "w"); if (!s) die(0, "can't write temp file");
    fputs(text, s); fclose(s); written[i] = csources[i] = b.s; }
  if (nexterns) { FILE *x = fopen(efile, "w"); if (!x) die(0, "can't write temp file"); fputs(E.s, x); fclose(x);
    char *strict[] = {cc, "-O2", "-fwrapv", "-Werror=implicit-function-declaration", "-Werror=int-conversion", "-Werror=incompatible-pointer-types",
#ifdef __APPLE__
      "-I/opt/homebrew/include",
#endif
      "-c", efile, "-o", eobj, 0};
    r = spawn(strict);
    if (r) fprintf(stderr, "a C declaration failed to compile: check the extern name, header and types (is the library's development package installed?)\n"); }
  char *args[600]; int n = 0;
  args[n++] = cc; args[n++] = "-O2"; args[n++] = "-fwrapv"; args[n++] = "-w";
#ifdef __APPLE__
  args[n++] = "-I/opt/homebrew/include"; args[n++] = "-L/opt/homebrew/lib";
#endif
  args[n++] = cfile; if (nexterns) args[n++] = eobj;
  for (int i = 0; i < ncsources; i++) args[n++] = csources[i];
  args[n++] = "-o"; args[n++] = (char*)target;
  for (int i = 0; i < nlibs; i++) { Buf b = {0}; out(&b, "-l%s", libs[i]); args[n++] = b.s; }
  if (uses_gfx) args[n++] = "-lraylib";
  args[n++] = "-lm"; args[n] = 0;
  if (!r) r = spawn(args);
  if (!r && !build) { rest[0] = exe; r = spawn(rest); }
  for (int i = 0; i < ncsources; i++) if (written[i]) unlink(written[i]);
  unlink(cfile); unlink(exe); if (nexterns) { unlink(efile); unlink(eobj); } rmdir(dir);
  if (r && build) die(0, "C compiler failed");
  if (r && uses_gfx) fputs("note: graphics programs need raylib installed (see docs/GRAPHICS.md)\n", stderr);
  return r;
}
