#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#define MAXFD 1024
#define MAXLINE 65536
static struct { char *buf; size_t n; char *line; } c[MAXFD];
static int keep(int fd) { if (fd < 0) return -1; if (fd >= MAXFD) { close(fd); return -1; } fcntl(fd, F_SETFD, FD_CLOEXEC); signal(SIGPIPE, SIG_IGN);
  free(c[fd].buf); free(c[fd].line); c[fd].buf = malloc(MAXLINE); c[fd].line = calloc(1, 1); c[fd].n = 0; if (!c[fd].buf || !c[fd].line) { close(fd); return -1; } return fd; }
static int ready(int fd, long long ms) { struct pollfd p = {fd, POLLIN, 0}; return poll(&p, 1, ms < 0 ? -1 : ms > 86400000 ? 86400000 : (int)ms) > 0; }
long long an_listen(long long port, _Bool everyone) {
  if (port < 1 || port > 65535) return -1;
  int fd = socket(AF_INET, SOCK_STREAM, 0), yes = 1; if (fd < 0) return -1; setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
  struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(everyone ? INADDR_ANY : INADDR_LOOPBACK);
  if (bind(fd, (struct sockaddr *)&a, sizeof a) || listen(fd, 64)) { close(fd); return -1; } return keep(fd); }
long long an_accept(long long server, long long ms) { if (server < 0 || server >= MAXFD || !ready(server, ms)) return -1; return keep(accept(server, 0, 0)); }
long long an_connect(const char *host, long long port) {
  if (port < 1 || port > 65535) return -1; struct addrinfo h = {0}, *r; h.ai_family = AF_INET; h.ai_socktype = SOCK_STREAM; char p[8]; snprintf(p, 8, "%lld", port);
  if (getaddrinfo(host, p, &h, &r)) return -1; int fd = socket(r->ai_family, r->ai_socktype, r->ai_protocol);
  if (fd >= 0 && connect(fd, r->ai_addr, r->ai_addrlen)) { close(fd); fd = -1; } freeaddrinfo(r); return keep(fd); }
/* 1: a line is ready, 0: nothing yet, -1: closed (or the line was too long) */
long long an_next(long long fd, long long ms) {
  if (fd < 0 || fd >= MAXFD || !c[fd].buf) return -1;
  for (;;) {
    char *e = memchr(c[fd].buf, '\n', c[fd].n);
    if (e) { size_t len = e - c[fd].buf; free(c[fd].line); c[fd].line = malloc(len + 1); if (!c[fd].line) return -1;
      memcpy(c[fd].line, c[fd].buf, len); c[fd].line[len] = 0; c[fd].n -= len + 1; memmove(c[fd].buf, e + 1, c[fd].n); return 1; }
    if (c[fd].n == MAXLINE) return -1;
    if (!ready(fd, ms)) return 0;
    ssize_t k = recv(fd, c[fd].buf + c[fd].n, MAXLINE - c[fd].n, 0); if (k <= 0) return -1; c[fd].n += k; ms = 0;
  } }
const char *an_line(long long fd) { return fd >= 0 && fd < MAXFD && c[fd].line ? c[fd].line : ""; }
_Bool an_send(long long fd, const char *s) { if (fd < 0 || fd >= MAXFD || !c[fd].buf) return 0; size_t n = strlen(s);
  while (n) { ssize_t k = send(fd, s, n, 0); if (k <= 0) return 0; s += k; n -= k; } return 1; }
void an_close(long long fd) { if (fd < 0 || fd >= MAXFD || !c[fd].buf) return; close(fd); free(c[fd].buf); free(c[fd].line); c[fd].buf = c[fd].line = 0; }
