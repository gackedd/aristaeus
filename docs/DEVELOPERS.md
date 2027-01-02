# Developing the Aristaeus compiler

## Pipeline
source -> tokens -> syntax tree -> type check -> C -> gcc/clang `-O2` -> program

| File in src/ | Job |
|---|---|
| main.c | includes the others; the compiler builds as one unit, so order matters |
| util.c | errors, memory, text buffers, the `Type` system, the table of built-in natives |
| lexer.c | tokens, string escapes, imports |
| parser.c | builds `Node` trees |
| check.c | names, scopes, types, return paths, global-use order |
| codegen.c | writes C, including C calls and callbacks; `compile()` drives all the passes |
| pkg.c | `aris new`, `add`, `install`, `update` |
| driver.c | command line; runs the C compiler |
| gfx.c | raylib bindings, added only to programs that use graphics |
| runtime.c | copied into every program: errors, lists, maps, strings, files, garbage collector |

`build.sh` turns runtime.c and gfx.c into `*_str.h`, and everything in `lib/` into `std_str.h`,
which is how `import "std/..."` works. Never edit the generated files; edit the source and rebuild.

## Rules the code relies on
- A line number is `(file index << 20) + line`.
- Code generation puts each step in its own C temporary, so evaluation is left to right.
- The collector is conservative. It scans the stack, registers, the globals listed in
  `ari_roots` and the function values given to C. Allocate program data with `ari_gc`, never
  `malloc`, if it holds pointers or is returned to the program.
- A value that C is still using must stay visible to the collector until the call returns
  (`ARI_HOLD`).
- An error is a `longjmp`. It must never pass through C frames: each callback has its own
  catch point (`emit_trampolines`), and the error is raised again after the C call.
- Temporary `malloc` buffers inside the runtime must be freed there.

## Adding a built-in function
If it only needs a C function, add a row to `natives` in util.c and write `ari_NAME` in
runtime.c. Its last parameter is the line number. Otherwise:
1. parser.c: add the name to `builtin()`.
2. check.c, in `call()`: check the arguments and return the result type.
3. codegen.c, in the `E_CALL` case: emit the call.
4. runtime.c: write the function, allocating with `ari_gc`.

Either way, add a test to tests.sh and document it in STDLIB.md.

## Adding a statement
Add an `S_` value, parse it in `stmt_inner()`, check it in `one_stmt()`, emit it in `body()`.
If it can end a function, update `returns()`.

## Other things to know
- try/catch uses `setjmp`; named locals are `volatile` in functions that use `try`. Code that
  leaves a try block early (return, break, continue) must reset `ari_top`.
- Generics are compiled once per set of types: `instance()` in check.c clones the function body.
- Function types are interned by `fntype()` and become C typedefs.
- A function value points to `{code, captured values}`. Named functions used as values get a
  small wrapper.
- Size limits are listed in [LANGUAGE.md](LANGUAGE.md#limits). Change them there too.
- The compiler reports up to 20 errors, then stops.
- Needs a POSIX system (Linux, macOS, WSL).

## Testing
`sh tests.sh`. Each `t 'expected text' 'program'` line runs one program and looks for the text
in its output; `same name 'output' file.ari` compares the whole output. Tests with
`ARIS_GC_STRESS=1` collect at every allocation; put memory-related tests there.
Every ```` ```lua ```` block in docs/, README.md and the skill is compile-checked.
`sh bench/run.sh` times the cases that have been slow before.

To run under AddressSanitizer and UBSan, put this in a file `san-cc`, make it executable, and
run `ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 CC=$PWD/san-cc sh tests.sh`.

    #!/bin/sh
    exec gcc -fsanitize=address,undefined -fno-sanitize-recover=all -g "$@"

`detect_stack_use_after_return` must be off. It moves local variables off the stack, where the
collector can't find them, and the program then fails with a false use-after-free.

To see the generated C, temporarily print `C.s` in driver.c after `compile()`.
