/* Declarations matching SQLite's public ABI, used by the tests when the development header is not installed. */
typedef struct sqlite3 sqlite3; typedef struct sqlite3_stmt sqlite3_stmt;
#define SQLITE_OK 0
#define SQLITE_ROW 100
#define SQLITE_DONE 101
#define SQLITE_TRANSIENT ((void(*)(void*))-1)
int sqlite3_open(const char*, sqlite3**); int sqlite3_close(sqlite3*); const char *sqlite3_errmsg(sqlite3*);
int sqlite3_prepare_v2(sqlite3*, const char*, int, sqlite3_stmt**, const char**);
int sqlite3_bind_text(sqlite3_stmt*, int, const char*, int, void(*)(void*)); int sqlite3_bind_parameter_count(sqlite3_stmt*);
int sqlite3_step(sqlite3_stmt*); int sqlite3_column_count(sqlite3_stmt*); const unsigned char *sqlite3_column_text(sqlite3_stmt*, int); int sqlite3_finalize(sqlite3_stmt*);
#define SQLITE_INTEGER 1
#define SQLITE_FLOAT 2
#define SQLITE_NULL 5
int sqlite3_column_type(sqlite3_stmt*, int); long long sqlite3_column_int64(sqlite3_stmt*, int); double sqlite3_column_double(sqlite3_stmt*, int);
