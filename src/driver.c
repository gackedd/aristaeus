static int spawn(char *const argv[]) {
  pid_t p = fork(); if (p < 0) die(0, "can't start a process");
  if (!p) { execvp(argv[0], argv); perror(argv[0]); _exit(127); }
  int s; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 128;
}
int main(int argc, char **argv) {
  const char *cmd = 0, *o = 0; char *rest[64] = {0}; int nrest = 0;
  if (argc == 2 && !strcmp(argv[1], "version")) { puts("Aristaeus 0.11.0"); return 0; }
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
  lex(path, 0, 0); addtok(T_EOF, "end of file", 11, toks && ntok ? toks[ntok-1].line : 1); join_modules(); compile();
  if (!strcmp(cmd, "check")) { if (json) puts("{\"ok\":true}"); return 0; }
  char dir[] = "/tmp/arisXXXXXX", cfile[64], exe[64]; if (!mkdtemp(dir)) die(0, "can't make a temp folder");
  snprintf(cfile, 64, "%s/out.c", dir); snprintf(exe, 64, "%s/out", dir);
  FILE *c = fopen(cfile, "w"); if (!c) die(0, "can't write temp file"); fputs(C.s, c); fclose(c);
  int build = !strcmp(cmd, "build"); const char *target = build ? (o ? o : "a.out") : exe;
  char *cc = getenv("CC"); if (!cc) cc = "cc";
  char *args[] = {cc, "-O2", "-fwrapv", "-w", cfile, "-o", (char*)target, "-lm", uses_gfx ? "-lraylib" : 0, 0};
#ifdef __APPLE__
  char *mac[] = {cc, "-O2", "-fwrapv", "-w", "-I/opt/homebrew/include", cfile, "-o", (char*)target, "-L/opt/homebrew/lib", "-lm", uses_gfx ? "-lraylib" : 0, 0};
  int r = spawn(uses_gfx ? mac : args);
#else
  int r = spawn(args);
#endif
  if (!r && !build) { rest[0] = exe; r = spawn(rest); }
  unlink(cfile); unlink(exe); rmdir(dir);
  if (r && build) die(0, "C compiler failed");
  if (r && uses_gfx) fputs("note: graphics programs need raylib installed (see docs/GRAPHICS.md)\n", stderr);
  return r;
}
