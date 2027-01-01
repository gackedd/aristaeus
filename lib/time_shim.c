#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include <string.h>
#include <time.h>
long long at_now(void) { return (long long)time(0); }
static struct tm split(long long t, _Bool utc) { time_t x = t; struct tm v; memset(&v, 0, sizeof v); if (utc) gmtime_r(&x, &v); else localtime_r(&x, &v); return v; }
const char *at_format(long long t, const char *fmt, _Bool utc) { static char out[256]; struct tm v = split(t, utc); out[0] = 0; strftime(out, sizeof out, fmt, &v); return out; }
long long at_part(long long t, long long which, _Bool utc) { struct tm v = split(t, utc);
  int p[] = {v.tm_year + 1900, v.tm_mon + 1, v.tm_mday, v.tm_hour, v.tm_min, v.tm_sec, v.tm_wday}; return which >= 0 && which < 7 ? p[which] : 0; }
/* reads "2026-03-09 14:05:00" as UTC; returns -1 unless the whole text matches */
long long at_parse(const char *s) { struct tm v; memset(&v, 0, sizeof v); const char *end = strptime(s, "%Y-%m-%d %H:%M:%S", &v); return end && !*end ? (long long)timegm(&v) : -1; }
