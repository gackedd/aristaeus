/* ---------- projects and packages: a package is a git repository with a lib.ari ---------- */
#include <sys/stat.h>
#define DEPS "aris.deps"            /* one line per package: name url [tag or branch] */
#define PKGS "aris_packages"
static int run_cmd(char *const argv[]) {
  pid_t p = fork(); if (p < 0) return 1;
  if (!p) { execvp(argv[0], argv); perror(argv[0]); _exit(127); }
  int s; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 128;
}
static int good_name(const char *s) { if (!*s || *s == '-') return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') return 0; return 1; }
static int exists(const char *p) { struct stat s; return !stat(p, &s); }
#define LOCK "aris.lock"         /* name url commit: exactly what was installed */
typedef struct { char name[128], url[700], commit[70]; } Pin;
#define MAXPINS 512
static Pin locked[MAXPINS], done[MAXPINS]; static int nlocked, ndone;

/* runs git and returns the first line it prints */
static int git_line(char *out_, size_t n, const char *dir, const char *a, const char *b, const char *c) {
  int fd[2]; if (pipe(fd)) return 1;
  pid_t p = fork(); if (p < 0) { close(fd[0]); close(fd[1]); return 1; }
  if (!p) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); execlp("git", "git", "-C", dir, a, b, c, (char*)0); _exit(127); }
  close(fd[1]); size_t got = 0; ssize_t k; while (got + 1 < n && (k = read(fd[0], out_ + got, n - 1 - got)) > 0) got += k;
  close(fd[0]); out_[got] = 0; out_[strcspn(out_, "\r\n")] = 0;
  int s; waitpid(p, &s, 0); return !(WIFEXITED(s) && !WEXITSTATUS(s));
}
static int is_commit(const char *s) { size_t n = strlen(s); return (n == 40 || n == 64) && strspn(s, "0123456789abcdef") == n; }
static void read_lock(void) {
  FILE *f = fopen(LOCK, "r"); if (!f) return; char line[1024];
  while (nlocked < MAXPINS && fgets(line, sizeof line, f)) { Pin *p = &locked[nlocked];
    if (sscanf(line, "%127s %699s %69s", p->name, p->url, p->commit) == 3 && p->name[0] != '#' && is_commit(p->commit)) nlocked++; }
  fclose(f);
}
static int write_lock(void) {
  FILE *f = fopen(LOCK, "w"); if (!f) return 1;
  fputs("# written by aris; commit this file so everyone gets the same code\n", f);
  for (int i = 0; i < ndone; i++) fprintf(f, "%s %s %s\n", done[i].name, done[i].url, done[i].commit);
  return fclose(f) != 0;
}
static int fetch(const char *name, const char *url, const char *ref) {
  if (!good_name(name) || *url == '-' || strlen(name) > 127 || strlen(url) > 699 || (ref && *ref == '-')) { fprintf(stderr, "bad package entry '%s'\n", name); return 1; }
  for (int i = 0; i < ndone; i++) if (!strcmp(done[i].name, name)) {
    if (!strcmp(done[i].url, url)) return 0;
    fprintf(stderr, "two different packages are called %s:\n  %s\n  %s\n", name, done[i].url, url); return 1; }
  const char *want = 0; for (int i = 0; i < nlocked; i++) if (!strcmp(locked[i].name, name) && !strcmp(locked[i].url, url)) want = locked[i].commit;
  char dir[512], have[700]; snprintf(dir, sizeof dir, PKGS "/%s", name);
  if (!exists(dir)) {
    mkdir(PKGS, 0755); printf("fetching %s from %s\n", name, url); fflush(stdout);
    char *argv[16]; int n = 0; argv[n++] = "git"; argv[n++] = "-c"; argv[n++] = "protocol.ext.allow=never"; argv[n++] = "clone"; argv[n++] = "--quiet";
    if (!want && ref) { argv[n++] = "--branch"; argv[n++] = (char*)ref; }
    argv[n++] = "--"; argv[n++] = (char*)url; argv[n++] = dir; argv[n] = 0;
    if (run_cmd(argv)) { fprintf(stderr, "could not fetch %s\n", name); return 1; }
  } else if (git_line(have, sizeof have, dir, "config", "--get", "remote.origin.url") || strcmp(have, url)) {
    fprintf(stderr, "%s was installed from somewhere else; delete it and install again\n", dir); return 1; }
  if (want && git_line(have, sizeof have, dir, "checkout", "--quiet", want)) { fprintf(stderr, "the locked commit of %s is not available\n", name); return 1; }
  if (ndone >= MAXPINS) { fputs("too many packages\n", stderr); return 1; }
  Pin *p = &done[ndone]; strcpy(p->name, name); strcpy(p->url, url);
  if (git_line(p->commit, sizeof p->commit, dir, "rev-parse", "HEAD", (char*)0) || !is_commit(p->commit)) { fprintf(stderr, "can't tell which version of %s this is\n", name); return 1; }
  ndone++; return 0;
}
/* the project's own entries are taken first, then each package's dependencies */
static int resolve(const char *file, int depth) {
  FILE *f = fopen(file, "r"); if (!f) return 0;
  char line[1024]; int bad = 0, first = ndone;
  while (fgets(line, sizeof line, f)) {
    char name[128], url[700], ref[128]; int n = sscanf(line, "%127s %699s %127s", name, url, ref);
    if (n < 2 || name[0] == '#') continue;
    bad |= fetch(name, url, n == 3 ? ref : 0);
  }
  fclose(f);
  for (int i = first, last = ndone; i < last && depth < 16; i++) { char sub[512]; snprintf(sub, sizeof sub, PKGS "/%s/" DEPS, done[i].name); bad |= resolve(sub, depth + 1); }
  return bad;
}
static int install(void) { read_lock(); if (resolve(DEPS, 0)) return 1; return write_lock(); }
static int update(void) {   /* forget the locked versions and fetch the newest ones */
  read_lock();
  for (int i = 0; i < nlocked; i++) if (good_name(locked[i].name)) { char dir[512]; snprintf(dir, sizeof dir, PKGS "/%.127s", locked[i].name);
    char *rm[] = {"rm", "-rf", "--", dir, 0}; run_cmd(rm); }
  nlocked = 0; if (resolve(DEPS, 0)) return 1; return write_lock();
}
static int add(const char *name, const char *url, const char *ref) {
  read_lock(); if (resolve(DEPS, 0)) return 1;
  int listed = 0; for (int i = 0; i < ndone; i++) listed |= !strcmp(done[i].name, name) && !strcmp(done[i].url, url);
  int before = ndone; if (fetch(name, url, ref)) return 1;
  if (listed) { puts("already installed"); return write_lock(); }
  FILE *f = fopen(DEPS, "a"); if (!f) return 1;
  fprintf(f, "%s %s%s%s\n", name, url, ref ? " " : "", ref ? ref : ""); fclose(f);
  if (ndone > before) { char sub[512]; snprintf(sub, sizeof sub, PKGS "/%s/" DEPS, name); if (resolve(sub, 1)) return 1; }
  printf("added. use it with: import \"pkg/%s\"\n", name); return write_lock();
}
static int put(const char *path, const char *text) { FILE *f = fopen(path, "w"); if (!f) return 1; fputs(text, f); return fclose(f) != 0; }
static int new_project(const char *name) {
  if (!good_name(name)) { fputs("use letters, numbers, - and _ for a project name\n", stderr); return 1; }
  if (mkdir(name, 0755)) { fprintf(stderr, "can't create folder '%s' (does it exist?)\n", name); return 1; }
  char p[512]; int bad = 0;
  snprintf(p, sizeof p, "%s/main.ari", name); bad |= put(p, "print(\"hello from Aristaeus\")\n");
  snprintf(p, sizeof p, "%s/" DEPS, name); bad |= put(p, "# name url [tag]\n");
  snprintf(p, sizeof p, "%s/.gitignore", name); bad |= put(p, PKGS "/\na.out\n");
  if (!bad) printf("created %s. next: cd %s && aris run main.ari\n", name, name);
  return bad;
}
