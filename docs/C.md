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
| Aristaeus | C parameter | can be returned |
|---|---|---|
| `int` | `long long` | yes |
| `float` | `double` | yes |
| `bool` | `_Bool` | yes |
| `string` | `const char *` | yes |
| `ptr` | `void *` | yes |
| `[int]` | `long long *items, long long count` | no |
| `[float]` | `double *items, long long count` | no |
| `[string]` | `const char **items, long long count` | no |
| `fn(A, B) -> R` | `R (*f)(void *data, A, B), void *data` | no |

No `->` means `void`. `is_null(p)` tests a pointer and `null_ptr()` makes an empty one.
A C function takes at most 16 Aristaeus parameters.

## Your own C file
Many C functions need a struct, an output pointer, another integer type or a constant. Write a
few lines of C around them and name the file where the header would go. The path is relative to
the `.ari` file.

    extern "shim.c" fn box(value: int) -> ptr
    extern "shim.c" fn unbox(p: ptr) -> int

`lib/sqlite.ari`, `lib/time.ari` and `lib/tcp.ari` are written this way and make good models.

## Passing lists
    // shim.c
    void squares(long long *items, long long count) {
      for (long long i = 0; i < count; i++) items[i] = i * i;
    }

```lua
extern "shim.c" fn squares(xs: [int])
var xs = [0, 0, 0]
squares(xs)          -- xs is now [0, 1, 4]
```
- For `[int]` and `[float]`, C works on the list itself, so its writes are visible. It can't
  change the length. For `[string]`, C gets a temporary array of the strings; don't write to it.
- The pointer is valid only during the call. Copy what C needs to keep.
- With a count of 0 the pointer may be NULL.
- Don't change a list from a callback while C is reading it.

## Callbacks
A parameter of type `fn(...)` gives C a function pointer and a `data` value. C must pass `data`
back as the first argument.

    // shim.c
    void each(long long count, void (*f)(void *, long long), void *data) {
      for (long long i = 1; i <= count; i++) f(data, i);
    }

```lua
extern "shim.c" fn each(count: int, f: scoped fn(int))
var total = [0]
each(3, fn(i: int) total[1] += i end)
print(total[1])      -- 6
```
Libraries that order the arguments differently need a small C function of your own in between.

- Callback parameters can be `int`, `float`, `bool`, `string` or `ptr`. It can return `int`,
  `float`, `bool`, `ptr` or nothing, but not a string.
- A string given to a callback is copied. Passing NULL is an error.
- An error inside a callback does not jump through C. The callback returns 0 to C, later
  callbacks return 0 without running, and the error is raised when the C call returns, where
  `try` can catch it. So C code should finish normally even when callbacks return 0.
- C may store the function and `data` and call it later. Errors are then raised when the C call
  that ran the callback returns.
- Callbacks may only be called on the main thread. From another thread the program stops.
  Never call one from a signal handler.
- **Memory:** every different function value passed to C is kept for the life of the program,
  because C may still hold it. A named function, or one closure reused, costs nothing extra.
- If C only calls the function **during this call** and never stores it, write `scoped fn(...)`.
  It is then freed like any other value, so you can create a new closure every time. If C does
  store a scoped callback and calls it later, the program can crash or corrupt memory.

## Rules
- A string passed to C is read-only and is only valid during the call. Copy it if C keeps it.
- A returned string is copied. Aristaeus does not free the C original, so return a static buffer
  or manage it yourself. Returning NULL is an error.
- The garbage collector does not look inside C memory, and never frees a `ptr`.
- Lists of other types, maps and structs cannot be passed.
- C code is not checked. A wrong declaration or a bug in it can crash or corrupt the program.
