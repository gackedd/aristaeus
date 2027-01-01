/* ---------- projects and packages: a package is a git repository with a lib.ari ---------- */
#include <sys/stat.h>
#include <dirent.h>
#include <stdint.h>
#define DEPS "aris.deps"            /* one line per package: name url [tag or branch] */
#define PKGS "aris_packages"
static int run_cmd(char *const argv[]) {
  pid_t p = fork(); if (p < 0) return 1;
  if (!p) { execvp(argv[0], argv); perror(argv[0]); _exit(127); }
  int s; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 128;
}
static int good_name(const char *s) { if (!*s || *s == '-') return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') return 0; return 1; }
static int exists(const char *p) { struct stat s; return !stat(p, &s); }
#define LOCK "aris.lock"         /* name url tag commit sha256-of-the-files */
typedef struct { char name[128], url[700], ref[128], commit[70], hash[70]; int staged; } Pin;
#define MAXPINS 512
static Pin locked[MAXPINS], done[MAXPINS]; static int nlocked, ndone;
static char staging[64];         /* new copies go here until every package has been fetched */

static void remove_tree(const char *path) { char *rm[] = {"rm", "-rf", "--", (char*)path, 0}; run_cmd(rm); }
static int git_line(char *out_, size_t n, const char *dir, const char *a, const char *b, const char *c) {
  int fd[2]; if (pipe(fd)) return 1;
  pid_t p = fork(); if (p < 0) { close(fd[0]); close(fd[1]); return 1; }
  if (!p) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); execlp("git", "git", "-C", dir, a, b, c, (char*)0); _exit(127); }
  close(fd[1]); size_t got = 0; ssize_t k; while (got + 1 < n && (k = read(fd[0], out_ + got, n - 1 - got)) > 0) got += k;
  close(fd[0]); out_[got] = 0; out_[strcspn(out_, "\r\n")] = 0;
  int s; waitpid(p, &s, 0); return !(WIFEXITED(s) && !WEXITSTATUS(s));
}

/* SHA-256, used to notice any change to an installed package */
typedef struct { uint32_t h[8]; unsigned char buf[64]; uint64_t len; } Sha;
static void sha_block(Sha *s) {
  static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
  #define RR(x,n) (((x) >> (n)) | ((x) << (32 - (n))))
  uint32_t w[64], v[8]; for (int i = 0; i < 16; i++) w[i] = (uint32_t)s->buf[4*i] << 24 | (uint32_t)s->buf[4*i+1] << 16 | (uint32_t)s->buf[4*i+2] << 8 | s->buf[4*i+3];
  for (int i = 16; i < 64; i++) w[i] = w[i-16] + (RR(w[i-15],7) ^ RR(w[i-15],18) ^ (w[i-15] >> 3)) + w[i-7] + (RR(w[i-2],17) ^ RR(w[i-2],19) ^ (w[i-2] >> 10));
  memcpy(v, s->h, sizeof v);
  for (int i = 0; i < 64; i++) {
    uint32_t t1 = v[7] + (RR(v[4],6) ^ RR(v[4],11) ^ RR(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
    uint32_t t2 = (RR(v[0],2) ^ RR(v[0],13) ^ RR(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
    memmove(v + 1, v, 7 * sizeof *v); v[4] += t1; v[0] = t1 + t2; }
  for (int i = 0; i < 8; i++) s->h[i] += v[i];
  #undef RR
}
static void sha_add(Sha *s, const void *data, size_t n) { const unsigned char *p = data; while (n--) { s->buf[s->len++ % 64] = *p++; if (s->len % 64 == 0) sha_block(s); } }
static void sha_end(Sha *s, char *hex) {
  uint64_t bits = s->len * 8; unsigned char one = 0x80, zero = 0; sha_add(s, &one, 1); while (s->len % 64 != 56) sha_add(s, &zero, 1);
  for (int i = 7; i >= 0; i--) { unsigned char c = bits >> (8 * i); sha_add(s, &c, 1); }
  for (int i = 0; i < 8; i++) snprintf(hex + 8 * i, 9, "%08x", s->h[i]);
}
static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* every file's path, kind, size and contents, in a fixed order; .git is left out */
static int hash_dir(Sha *s, const char *root, const char *rel, int depth) {
  char path[4096]; if (depth > 32 || snprintf(path, sizeof path, "%s/%s", root, rel) >= (int)sizeof path) return 1;
  DIR *d = opendir(path); if (!d) return 1;
  char **names = 0; size_t n = 0; struct dirent *e;
  while ((e = readdir(d))) { if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || !strcmp(e->d_name, ".git")) continue;
    names = realloc(names, (n + 1) * sizeof *names); if (!names) exit(1); names[n] = strdup(e->d_name); n++; }
  closedir(d); if (n) qsort(names, n, sizeof *names, by_name);
  int bad = 0;
  for (size_t i = 0; i < n && !bad; i++) {
    char sub[4096], full[4096], head[4200]; struct stat st;
    if (snprintf(sub, sizeof sub, "%s%s%s", rel, *rel ? "/" : "", names[i]) >= (int)sizeof sub || snprintf(full, sizeof full, "%s/%s", root, sub) >= (int)sizeof full || lstat(full, &st)) { bad = 1; break; }
    if (S_ISDIR(st.st_mode)) { sha_add(s, head, snprintf(head, sizeof head, "d %s", sub) + 1); bad = hash_dir(s, root, sub, depth + 1); }
    else if (S_ISLNK(st.st_mode)) { char to[4096]; ssize_t k = readlink(full, to, sizeof to); if (k < 0) bad = 1; else { sha_add(s, head, snprintf(head, sizeof head, "l %s %zd", sub, k) + 1); sha_add(s, to, k); } }
    else { FILE *f = fopen(full, "rb"); if (!f) { bad = 1; break; } sha_add(s, head, snprintf(head, sizeof head, "f %s %lld", sub, (long long)st.st_size) + 1);
      char buf[4096]; size_t k; while ((k = fread(buf, 1, sizeof buf, f)) > 0) sha_add(s, buf, k); bad = ferror(f); fclose(f); }
  }
  for (size_t i = 0; i < n; i++) free(names[i]); free(names); return bad;
}
static int dir_hash(const char *dir, char *hex) {
  Sha s = { {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}, {0}, 0 };
  if (hash_dir(&s, dir, "", 0)) return 1; sha_end(&s, hex); return 0;
}

static int is_hex(const char *s, size_t n) { return strlen(s) == n && strspn(s, "0123456789abcdef") == n; }
static int is_commit(const char *s) { return is_hex(s, 40) || is_hex(s, 64); }
static void read_lock(void) {
  FILE *f = fopen(LOCK, "r"); if (!f) return; char line[1200];
  while (nlocked < MAXPINS && fgets(line, sizeof line, f)) { Pin *p = &locked[nlocked]; char c[128], d[70], e[70];
    int n = sscanf(line, "%127s %699s %127s %69s %69s", p->name, p->url, c, d, e);
    if (n == 5 && p->name[0] != '#' && is_commit(d) && is_hex(e, 64)) { strcpy(p->ref, c); strcpy(p->commit, d); strcpy(p->hash, e); nlocked++; }
    else if (n == 3 && p->name[0] != '#' && is_commit(c)) { strcpy(p->ref, "-"); snprintf(p->commit, sizeof p->commit, "%s", c); p->hash[0] = 0; nlocked++; } }
  fclose(f);
}
static int write_lock(void) {
  FILE *f = fopen(LOCK ".tmp", "w"); if (!f) return 1;
  fputs("# written by aris; commit this file so everyone gets the same code\n", f);
  for (int i = 0; i < ndone; i++) fprintf(f, "%s %s %s %s %s\n", done[i].name, done[i].url, done[i].ref, done[i].commit, done[i].hash);
  if (fclose(f)) return 1; return rename(LOCK ".tmp", LOCK) != 0;
}
static void place(char *out_, size_t n, const Pin *p) { snprintf(out_, n, "%s/%.127s", p->staged ? staging : PKGS, p->name); }
static int clone_into(const char *dir, const char *url, const char *ref, const char *commit) {
  char *argv[16]; int n = 0; argv[n++] = "git"; argv[n++] = "-c"; argv[n++] = "protocol.ext.allow=never"; argv[n++] = "-c"; argv[n++] = "core.autocrlf=false";
  argv[n++] = "clone"; argv[n++] = "--quiet"; if (!commit && ref) { argv[n++] = "--branch"; argv[n++] = (char*)ref; }
  argv[n++] = "--"; argv[n++] = (char*)url; argv[n++] = (char*)dir; argv[n] = 0;
  if (run_cmd(argv)) return 1;
  char line[100]; return commit && git_line(line, sizeof line, dir, "checkout", "--quiet", commit);
}
static int fetch(const char *name, const char *url, const char *ref) {
  if (!good_name(name) || *url == '-' || strlen(name) > 127 || strlen(url) > 699 || (ref && (*ref == '-' || strlen(ref) > 127))) { fprintf(stderr, "bad package entry '%s'\n", name); return 1; }
  const char *tag = ref ? ref : "-";
  for (int i = 0; i < ndone; i++) if (!strcmp(done[i].name, name)) {
    if (strcmp(done[i].url, url)) { fprintf(stderr, "two different packages are called %s:\n  %s\n  %s\n", name, done[i].url, url); return 1; }
    if (strcmp(done[i].ref, tag)) fprintf(stderr, "note: %s is wanted at both %s and %s; using %s\n", name, done[i].ref, tag, done[i].ref);
    return 0; }
  if (ndone >= MAXPINS) { fputs("too many packages\n", stderr); return 1; }
  /* a lock entry counts only if both the address and the tag are still what was locked */
  const Pin *pin = 0; for (int i = 0; i < nlocked; i++) if (!strcmp(locked[i].name, name) && !strcmp(locked[i].url, url) && !strcmp(locked[i].ref, tag)) pin = &locked[i];
  Pin *p = &done[ndone]; memset(p, 0, sizeof *p); strcpy(p->name, name); strcpy(p->url, url); strcpy(p->ref, tag);
  char dir[512], hash[70], head[70]; snprintf(dir, sizeof dir, PKGS "/%s", name);
  if (pin && exists(dir)) {
    if (git_line(head, sizeof head, dir, "rev-parse", "HEAD", (char*)0) || dir_hash(dir, hash)) { fprintf(stderr, "can't check %s; delete it and install again\n", dir); return 1; }
    if (!strcmp(head, pin->commit)) {
      if (pin->hash[0] && strcmp(hash, pin->hash)) { fprintf(stderr, "%s has been changed since it was installed; delete it or run aris update\n", dir); return 1; }
      strcpy(p->commit, head); strcpy(p->hash, hash); ndone++; return 0; } }
  p->staged = 1; place(dir, sizeof dir, p); printf("fetching %s from %s\n", name, url); fflush(stdout);
  if (clone_into(dir, url, ref, pin ? pin->commit : 0)) { fprintf(stderr, "could not fetch %s\n", name); return 1; }
  if (git_line(p->commit, sizeof p->commit, dir, "rev-parse", "HEAD", (char*)0) || !is_commit(p->commit) || dir_hash(dir, p->hash)) { fprintf(stderr, "can't check what was fetched for %s\n", name); return 1; }
  if (pin && pin->hash[0] && strcmp(p->hash, pin->hash)) { fprintf(stderr, "the files for %s do not match aris.lock\n", name); return 1; }
  ndone++; return 0;
}
/* the project's own entries are taken first, then each package's dependencies */
static int resolve(const char *file, int depth, int nested) {
  FILE *f = fopen(file, "r"); if (!f) return 0;
  char line[1024]; int bad = 0, first = ndone;
  while (!bad && fgets(line, sizeof line, f)) {
    char name[128], url[700], ref[128]; int n = sscanf(line, "%127s %699s %127s", name, url, ref);
    if (n < 2 || name[0] == '#') continue;
    if (nested && url[0] == '.') { fprintf(stderr, "a package may not depend on a relative path (%s)\n", url); bad = 1; break; }
    bad |= fetch(name, url, n == 3 ? ref : 0);
  }
  fclose(f);
  for (int i = first, last = ndone; !bad && i < last && depth < 16; i++) { char dir[512], sub[600]; place(dir, sizeof dir, &done[i]); snprintf(sub, sizeof sub, "%s/" DEPS, dir); bad |= resolve(sub, depth + 1, 1); }
  return bad;
}
static int begin(void) {
  read_lock(); mkdir(PKGS, 0755); snprintf(staging, sizeof staging, PKGS "/.new-XXXXXX");
  if (!mkdtemp(staging)) { fputs("can't create a temporary folder\n", stderr); return 1; } return 0;
}
/* only now that everything was fetched are the installed copies replaced */
static int finish(int bad) {
  for (int i = 0; !bad && i < ndone; i++) if (done[i].staged) {
    char from[512], to[512], old[600]; place(from, sizeof from, &done[i]); snprintf(to, sizeof to, PKGS "/%.127s", done[i].name); snprintf(old, sizeof old, "%s/old-%d", staging, i);
    if (exists(to) && rename(to, old)) bad = 1;
    else if (rename(from, to)) { rename(old, to); bad = 1; } }
  if (!bad) bad = write_lock();
  remove_tree(staging); if (bad) fputs("nothing was updated\n", stderr); return bad;
}
static int install(void) { if (begin()) return 1; return finish(resolve(DEPS, 0, 0)); }
static int update(void) { if (begin()) return 1; nlocked = 0; return finish(resolve(DEPS, 0, 0)); }   /* ignore locked versions */
static int add(const char *name, const char *url, const char *ref) {
  FILE *f = fopen(DEPS, "r"); char line[1024], have[128];
  if (f) { while (fgets(line, sizeof line, f)) if (sscanf(line, "%127s", have) == 1 && !strcmp(have, name)) { fclose(f); fprintf(stderr, "%s is already listed; edit " DEPS " to change it\n", name); return 1; } fclose(f); }
  if (begin()) return 1;
  int bad = resolve(DEPS, 0, 0); int before = ndone; if (!bad) bad = fetch(name, url, ref);
  if (!bad && ndone > before) { char dir[512], sub[600]; place(dir, sizeof dir, &done[before]); snprintf(sub, sizeof sub, "%s/" DEPS, dir); bad = resolve(sub, 1, 1); }
  if (finish(bad)) return 1;
  f = fopen(DEPS, "a"); if (!f) return 1;
  fprintf(f, "%s %s%s%s\n", name, url, ref ? " " : "", ref ? ref : ""); if (fclose(f)) return 1;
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
