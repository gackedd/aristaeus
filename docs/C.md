# Calling C

Anything with a C interface can be used from Aristaeus without changing the compiler.

## A function from a header
```lua
link "z"                                   -- adds -lz
extern "math.h" fn cbrt(x: float) -> float
extern "zlib.h" fn zlibVersion() -> string
print(cbrt(27), zlibVersion())
```
`extern` without a header declares the function itself. The C compiler must be able to find the
header and library, so install the development package (for example `libsqlite3-dev`).

## Types
| Aristaeus | C |
|---|---|
| `int` | `long long` |
| `float` | `double` |
| `bool` | `_Bool` |
| `string` | `const char *` |
| `ptr` | `void *` |
| no `->` | `void` |

`is_null(p)` tests a pointer and `null_ptr()` makes an empty one.

## Your own C file
Many C functions need a struct, an output pointer or a constant. Write a few lines of C around
them and name the file where the header would go. The path is relative to the `.ari` file.

    extern "shim.c" fn box(value: int) -> ptr
    extern "shim.c" fn unbox(p: ptr) -> int

`lib/sqlite.ari`, `lib/time.ari` and `lib/tcp.ari` are written this way and make good models.

## Rules
- A string passed to C is read-only and may be freed after the call. Copy it if C keeps it.
- A returned string is copied. Aristaeus does not free the C original, so return a static buffer
  or manage it yourself. Returning NULL is an error.
- The garbage collector does not look inside C memory, and never frees a `ptr`.
- C code cannot call back into Aristaeus.
- Lists and structs cannot be passed.
- C code is not checked. A wrong declaration or a bug in it can crash or corrupt the program.
