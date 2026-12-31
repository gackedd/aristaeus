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
static int fetch(const char *name, const char *url, const char *ref) {
  char dir[512]; snprintf(dir, sizeof dir, PKGS "/%s", name);
  if (!good_name(name) || *url == '-' || (ref && *ref == '-')) { fprintf(stderr, "bad package entry '%s'\n", name); return 1; }
  if (exists(dir)) return 0;
  mkdir(PKGS, 0755); printf("fetching %s\n", name); fflush(stdout);
  char *plain[] = {"git", "clone", "--quiet", "--depth", "1", "--", (char*)url, dir, 0};
  char *tagged[] = {"git", "clone", "--quiet", "--depth", "1", "--branch", (char*)ref, "--", (char*)url, dir, 0};
  if (run_cmd(ref ? tagged : plain)) { fprintf(stderr, "could not fetch %s\n", name); return 1; }
  return 0;
}
/* reads a deps file, fetching each entry and then that package's own dependencies */
static int install(const char *file, int depth) {
  FILE *f = fopen(file, "r"); if (!f) return 0;
  char line[1024]; int bad = 0;
  while (fgets(line, sizeof line, f)) {
    char name[128], url[700], ref[128]; int n = sscanf(line, "%127s %699s %127s", name, url, ref);
    if (n < 2 || name[0] == '#') continue;
    char sub[512]; snprintf(sub, sizeof sub, PKGS "/%s", name); int had = exists(sub);
    if (fetch(name, url, n == 3 ? ref : 0)) { bad = 1; continue; }
    if (!had && depth < 16) { snprintf(sub, sizeof sub, PKGS "/%s/" DEPS, name); bad |= install(sub, depth + 1); }
  }
  fclose(f); return bad;
}
static int add(const char *name, const char *url, const char *ref) {
  if (fetch(name, url, ref)) return 1;
  FILE *f = fopen(DEPS, "r"); char line[1024], have[128];
  if (f) { while (fgets(line, sizeof line, f)) if (sscanf(line, "%127s", have) == 1 && !strcmp(have, name)) { fclose(f); puts("already listed in " DEPS); return 0; } fclose(f); }
  f = fopen(DEPS, "a"); if (!f) return 1;
  fprintf(f, "%s %s%s%s\n", name, url, ref ? " " : "", ref ? ref : ""); fclose(f);
  char sub[512]; snprintf(sub, sizeof sub, PKGS "/%s/" DEPS, name); install(sub, 1);
  printf("added. use it with: import \"pkg/%s\"\n", name); return 0;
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
