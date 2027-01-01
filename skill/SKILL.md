---
name: aristaeus
description: Write, run, debug and explain programs in Aristaeus 0.13, the user's own typed, Luau-style language (.ari files). Use whenever the user mentions Aristaeus or .ari files, asks for code "in my language", or wants to change the Aristaeus compiler.
---

# Aristaeus 0.13

A general-purpose language: command line apps, files, JSON, web requests through curl,
networking, and 2D and 3D games through raylib.

Do not guess the syntax from Lua or Luau. Before writing code, read `references/LANGUAGE.md`,
plus `STDLIB.md` for built-ins and `GRAPHICS.md` for games. These files and `compiler/` are the
truth for this version. If something else you have been told disagrees, check the source.

Quick facts:
- Has: structs, enums with data, `match`, generics, `Option<T>`, lists, maps, `try`/`catch`,
  closures (capture by value), modules (`import "x.ari" as x`), 3D shapes and model files.
- Lacks: classes, nil, shared-memory threads, callbacks from C, lighting and shadows.
- Lists start at 1. `let` can't be reassigned. Function signatures need types.

New: call C with `link` and `extern` (read `references/C.md`), run work in parallel with
`spawn`/`await`, and use `lib/sqlite.ari`, `lib/time.ari`, `lib/tcp.ari`. If Aristaeus lacks
something, write a library with `extern` before thinking about changing the compiler.

## Test what you write
Copy `compiler/` to a writable folder, then:

    sh build.sh
    ./aris check program.ari --json
    ./aris run program.ari

If you can't run code, say the program is untested. You can't see a game window, so say
graphics are unverified.

When changing the compiler, edit `compiler/src/`, add a test to `tests.sh`, run `sh tests.sh`,
and tell the user which files to replace.
