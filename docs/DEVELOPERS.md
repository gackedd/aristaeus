# Developing the Aristaeus compiler

## Pipeline
source -> tokens -> syntax tree -> type check -> C -> gcc/clang `-O2` -> program

| File in src/ | Job |
|---|---|
| main.c | includes the others; the compiler builds as one unit, so order matters |
| util.c | errors, memory, text buffers, the `Type` system |
| lexer.c | tokens, string escapes, imports |
| parser.c | builds `Node` trees |
| check.c | names, scopes, types, return paths, global-use order |
| codegen.c | writes C; `compile()` drives all the passes |
| pkg.c | `aris new`, `add`, `install` |
| driver.c | command line; runs the C compiler |
| gfx.c | raylib bindings, added only to programs that use graphics |
| runtime.c | copied into every program: errors, lists, maps, strings, files, garbage collector |

`build.sh` turns runtime.c into `runtime_str.h`. Never edit that generated file.

## Rules the code relies on
- A line number is `(file index << 20) + line`.
- Code generation puts each step in its own C temporary, so evaluation is left to right.
- The collector is conservative. It scans the stack, registers and the globals listed in
  `ari_roots`. Allocate program data with `ari_gc`, never `malloc`, if it holds pointers
  or is returned to the program.
- Temporary `malloc` buffers inside the runtime must be freed there.

## Adding a built-in function (example: `upper(s)`)
1. parser.c: add `"upper"` to `reserved()`.
2. check.c, in `call()`: check the argument count and types, return the result type.
3. codegen.c, in the `E_CALL` case: emit a call to `ari_upper`.
4. runtime.c: write `ari_upper`, allocating with `ari_gc`.
5. tests.sh: add a test. docs/LANGUAGE.md: document it.

## Adding a statement
Add an `S_` value and parse it in `stmt()`, check it in `stmts()`, emit it in `body()`.
If it can end a function, update `returns()`.

## Later features
- try/catch uses `setjmp`; named locals are `volatile` in programs that use `try`. Code that leaves
  a try block early (return, break, continue) must reset `ari_top`.
- Generics are compiled once per set of types: `instance()` in check.c clones the function body.
- Function types are interned by `fntype()` and become C typedefs.

## Closures
A function value points to `{code, captured values}`. An anonymous function's body is checked
where it is written (`check_lambda`), and lookups record captures. Named functions used as
values get a small wrapper.

`sh bench/run.sh` times the cases that have been slow before.

## Testing
`sh tests.sh`. Each `t 'expected text' 'program'` line runs one program and looks for the text
in its output. Tests between `export ARIS_GC_STRESS=1` and `unset` collect at every
allocation; put memory-related tests there.

To see generated C, temporarily print `C.s` in driver.c after `compile()`.

## Known limits
- The first compile error stops the compiler.
- Built-ins that need only a C function go in the `natives` table in util.c.
- Fixed maximums: 64 files, 256 functions, 256 globals, 128 structs, 16 parameters, 32 fields.
- `s[i]` scans the string, so indexing through a very long string is slow.
- Needs a POSIX system (Linux, macOS, WSL).
