---
name: aristaeus
description: Write, run, debug and explain programs in Aristaeus, the user's own typed, Luau-style language (.ari files). Use whenever the user mentions Aristaeus or .ari files, asks for code "in my language", or wants to change the Aristaeus compiler.
---

# Aristaeus

Aristaeus is new, so do not guess its syntax from Lua or Luau. Read
`references/LANGUAGE.md` before writing any code.

Differences that catch people out:
- Parameters and return values need types: `fn f(a: int) -> int`.
- `let` can't be reassigned; use `var`.
- Lists start at 1. There is no nil. `x.f(a)` means `f(x, a)`.
- `/` always gives a float; `//` and `%` are int only.
- Join strings with `..`, or interpolate with backticks: `` `hi {name}` ``.
- Aristaeus is general purpose: command line tools, file processing, networking and games.

Also available: `try ... catch e ... end` with `error()`, `enum` and `match`, `fn` values,
generic functions `fn f<T>()`. There are no closures, classes or nil. Read the reference for each.

Use `import "file.ari" as name` in multi-file programs, and `-> (int, int)` with
`let a, b = f()` to return several values.

## Test what you write
If you can run code, copy `compiler/` to a writable folder and build it:

    sh build.sh
    ./aris check program.ari --json
    ./aris run program.ari

Fix every error before giving the user the program. If you can't run code, say
that the program is untested.

When changing the compiler, edit `compiler/src/`, rebuild, run `sh tests.sh` in `compiler/`, add a test, test with a program that
uses the change, and tell the user which files to replace in their own copy.

## Games and graphics
Read `references/GRAPHICS.md`. Aristaeus has windows, shapes, text, images, sound, keyboard
and mouse through raylib. Without raylib or a screen you can still run `aris check`, but say
that you have not seen the game running.

It also has sprite rotation and animation, basic 3D and two-player networking: see `references/GRAPHICS.md`.

Also in 0.8: print and `==` work on lists, maps and structs; maps may have `int` keys;
`for k, v in map` and `for i, x in list`; `^` and bit operators. Still missing: closures,
generic structs, enums with data, optional values, threads, JSON.
