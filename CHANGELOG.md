# Changelog
## 0.15.0
New: `sort(list, before)` with your own comparison (stable, any item type); runtime errors show
who called; `float_text`; `std/utf8.ari`; `db.query_typed` keeps NULL and number types;
`tcp.connect_timeout`; `scoped fn(...)` for callbacks that C does not keep; TCP clients try IPv6
and IPv4, and `listen_public` accepts both (IPv6 is untested).

Fixed: `json.stringify` rounding numbers to 14 digits; `s[i]` and `substring` getting quadratically
slower when two long strings are used in turn.

Changed: `tcp.connect` now gives up after 30 seconds.
## 0.14.0
**Breaking changes**
- `http.get` and `http.post` return the HTTP status (such as 200) where they returned curl's exit
  code (0), and raise an error when there is no answer. Change `code == 0` to `status == 200`.
- The JSON parser rejects invalid input it used to accept.
- An import path starting `std/` now means a built-in library. Use `./std/` for your own folder.

New: callbacks from C (`fn(...)` parameters in `extern`), `[int]`, `[float]` and `[string]` lists
passed to C, and `import "std/..."` from any folder.

Fixed: `http.post` sending a local file when the data started with `@`; `http.get` reading local
files through `file://`; `{}` and `[]` in addresses being expanded; very slow `substring` on long
strings (a 3 MB JSON parse went from 9.9 s to 1.1 s); the compiler crashing on an `extern` with
more than 16 parameters; outdated developer docs.
## 0.13.0
`extern` and `link` to call C libraries and your own C files, the `ptr` type, parallel tasks with
`spawn` and `await`, and libraries for SQLite, dates and times, and multi-connection TCP.
New built-ins: `spawn`, `await`, `is_null`, `null_ptr`.
## 0.12.0
Fixed: compiler crash on tuples passed to unknown functions or read by field; changed package
tags being ignored; a failed update removing packages; relative package paths; `+=` on entries
indexed by an expression. `aris.lock` now records tags and file contents. Faster map lookups.
## 0.11.0
Fixed: an unrelated `try` slowing string building; undefined behaviour in loops ending at the
largest int; file handles leaking on failed reads; silent results from reading a folder and from
zero bytes in program output. Added `aris.lock`, `aris update`, `secure_random`, `run_bytes`,
keyed map hashing, private sockets, and several syntax errors per run.
## 0.10.0
Closures. All type errors reported together. Much higher size limits. Map removal is fast and
maps keep their order. Faster appends in loops and faster garbage collection.
## 0.9.0
Enums with data, generic structs and enums, built-in Option<T>, JSON library. Docs rewritten.
**Breaking:** `net_host` now accepts this computer only; use `net_host_public` for other machines.
Oversized network messages drop the connection. Deeply nested source is rejected.
## 0.8.0
Printing and == for lists, maps, structs and tuples; int map keys; for k, v and for i, item;
^, bit operators, hex, 1e6, block comments; while true counts as returning; insert, remove_at,
slice, contains, get, ord, chr, list_dir, read_bytes, write_bytes, run, input_ready; fonts and
more mouse input; lib/http.ari; faster string indexing.
## 0.7.0
`import ... as name`, multiple return values, built-in names are no longer reserved,
clamp/lerp/parse_int/parse_float/rgb, hex colors, lines, cylinders, 3D models.
## 0.6.0
try/catch and error(), enums, match, function values, generic functions, `aris new/add/install`,
list helpers, VS Code highlighting. New reserved words: enum, match, case, try, catch, error.
## 0.5.0
First public version: type-checked compiler, structs, lists, maps, imports, garbage collection,
string interpolation, compound assignment, method-style calls, standard library, files,
command line arguments, graphics, sound, basic 3D, networking.
