#include <sqlite3.h>
#include <stdlib.h>
void *aq_open(const char *path) { sqlite3 *db = 0; if (sqlite3_open(path, &db) != SQLITE_OK) { sqlite3_close(db); return 0; } return db; }
void aq_close(void *db) { sqlite3_close(db); }
const char *aq_error(void *db) { return sqlite3_errmsg(db); }
void *aq_prepare(void *db, const char *sql) {   /* exactly one statement */
  sqlite3_stmt *s = 0; const char *tail = 0;
  if (sqlite3_prepare_v2(db, sql, -1, &s, &tail) != SQLITE_OK) return 0;
  while (tail && (*tail == ' ' || *tail == '\n' || *tail == ';' || *tail == '\t' || *tail == '\r')) tail++;
  if (tail && *tail) { sqlite3_finalize(s); return 0; }
  return s; }
_Bool aq_bind(void *s, long long i, const char *v) { return sqlite3_bind_text(s, (int)i, v, -1, SQLITE_TRANSIENT) == SQLITE_OK; }
long long aq_params(void *s) { return sqlite3_bind_parameter_count(s); }
long long aq_step(void *s) { int r = sqlite3_step(s); return r == SQLITE_ROW ? 1 : r == SQLITE_DONE ? 0 : -1; }
long long aq_columns(void *s) { return sqlite3_column_count(s); }
const char *aq_column(void *s, long long i) { const unsigned char *t = sqlite3_column_text(s, (int)i); return t ? (const char *)t : ""; }
long long aq_type(void *s, long long i) { return sqlite3_column_type(s, (int)i); }
long long aq_int(void *s, long long i) { return sqlite3_column_int64(s, (int)i); }
double aq_double(void *s, long long i) { return sqlite3_column_double(s, (int)i); }
void aq_finish(void *s) { sqlite3_finalize(s); }
