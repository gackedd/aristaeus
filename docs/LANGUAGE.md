# Aristaeus language reference

## Basics
    -- a comment
    let name = "Bee"                  -- cannot be reassigned
    var count = 0                     -- can be reassigned
    var xs: [int] = []                -- empty lists need a type

Types: `int` (64-bit), `float`, `bool`, `string`, `[T]` (list of T).
An `int` can be used where a `float` is expected. The reverse needs `to_int`.

## Structs
    struct Player
      name: string
      hp: int
    end
    let p = Player("Ann", 100)    -- fields in order
    p.hp = p.hp - 5

Structs are shared, not copied. `let` stops `p` being reassigned; its fields can still change.
There is no nil, so a struct can refer to its own type only through a list.

## Control flow
    if x > 1 then ... elseif x == 1 then ... else ... end
    while x > 0 do ... end
    for i = 1, 10 do ... end          -- includes 10
    for i = 10, 1, -1 do ... end
    for item in xs do ... end
    break    continue

## Functions
    fn add(a: int, b: int) -> int
      return a + b
    end

Declare them in any order, at the top level. Leave out `->` if nothing is returned.
A function can read globals declared above it, and cannot be called before
a global it uses exists.

## Operators
- `+ - *` : int with int gives int; any float gives float
- `/` : always float
- `// %` : int only, rounds toward negative infinity
- `..` : joins strings (`"n = " .. str(5)`)
- `== ~= < > <= >=`, `and or not` (bool only)

Evaluation is left to right.

## Strings
Escapes: `\n \t \r \" \\`. Indexing and `len` count bytes, so non-English
characters take more than one. `s[1]` is the first byte.

## Maps
    var ages: {string: int} = {}
    var pets = {"Rex": 3, "Mia": 5}
    pets["Bo"] = 1                    -- add or change
    if has(pets, "Rex") then print(pets["Rex"]) end
    remove(pets, "Rex")
    for name in keys(pets) do print(name, pets[name]) end

Keys are strings. Reading a missing key is a runtime error. `remove` can change key order.

## Imports
    import "lib/math.ari"

Start the line with `import`. The path is relative to the file doing the import.
Each file is loaded once. All files share one set of names, and top-level code in
an imported file runs at the point of the import.

## Files
    write_file("notes.txt", "hello\n")
    append_file("notes.txt", "again\n")
    if file_exists("notes.txt") then print(read_file("notes.txt")) end

Text files only.

## Built-ins
| Name | Does |
|---|---|
| `print(a, b, ...)` | print values |
| `len(x)` | length of a string, list or map |
| `has(m, k)` / `remove(m, k)` / `keys(m)` | map operations |
| `read_file` `write_file` `append_file` `file_exists` | files |
| `push(list, v)` / `pop(list)` | add or remove at the end |
| `str(x)` | to string |
| `to_int(x)` / `to_float(x)` | convert a number or string |
| `sqrt(x)` | square root |
| `read_line()` | read a line of input |
| `check cond` | stop with an error if false (a keyword) |

Lists count from 1 and are shared, not copied, when passed around.

## Errors
Compile errors give the file and line; the compiler stops at the first one.
Runtime errors: bad index, divide by zero, integer overflow, bad conversion,
failed check, recursion deeper than 50,000.

## Memory
Memory is freed automatically by a mark-and-sweep garbage collector.

## Not yet
Closures, generic structs, enums with data, optional values, threads, JSON.

For windows, sound, live input and random numbers, see GRAPHICS.md. This is an early version: expect changes.

## Modern syntax
    let name = "Bee"
    print(`hi {name}, {2 + 2} jars`)    -- interpolation; no nested backticks
    count += 1                          -- also -= *= /= and ..= for strings
    let parts = "a,b".split(",")        -- x.f(a) means f(x, a), for any function

The left side of `+=` and friends must be a variable, field, or a list or map
entry indexed by a variable or literal.

## Standard library
| Call | Does |
|---|---|
| `split(s, sep)` / `join(list, sep)` | string to list and back |
| `trim(s)` `upper(s)` `lower(s)` | clean up text (upper and lower change a-z only) |
| `find(s, t)` | position of t in s, or 0 |
| `replace(s, a, b)` | replace every a with b |
| `substring(s, i, j)` | bytes i through j |
| `starts_with(s, t)` / `ends_with(s, t)` | true or false |
| `abs(x)` `min(a, b)` `max(a, b)` | int in, int out; any float gives float |
| `floor(x)` `ceil(x)` `round(x)` | float to int |
| `sin` `cos` `atan2` `pow` `sqrt` | float math, angles in radians |
| `sort(list)` / `reverse(list)` | change the list in place |
| `args()` | command line arguments as `[string]` |
| `env(name)` | environment variable, or "" |
| `exit(code)` | stop the program |

`aris run file.ari one two` passes `one` and `two` to `args()`.

## Error handling
    try
      let text = read_file("config.txt")
      if text == "" then error("config is empty") end
    catch problem
      print("using defaults:", problem)   -- problem is a string
    end

`try` catches `error(msg)` and runtime errors (bad index, missing file or map key, divide by
zero, overflow, failed `check`, deep recursion). `exit` is not caught. Uncaught errors stop
the program with the file and line. A caught message has no line number. Changes made before
the error stay made.

## Enums and match
    enum State Idle, Running, Done end
    let s = State.Idle
    match s
    case State.Idle then print("waiting")
    case State.Running, State.Done then print(s)    -- prints the name
    end

A `match` on an enum must cover every value or have `else`. `match` also works on `int` and
`string`, where `else` is required. Enum values carry no extra data.

## Functions as values
    fn twice(f: fn(int) -> int, x: int) -> int return f(f(x)) end
    print(twice(fn(n: int) -> int return n * 3 end, 2))     -- 18

Anonymous functions can use globals and their own parameters, but not the local variables of
the surrounding function (no closures yet). A function that uses a global must be created
after that global is declared. To call one stored in a list, put it in a variable first.

## Generics
    fn last<T>(xs: [T]) -> T return xs[len(xs)] end

Type names are worked out from the arguments. A generic body is checked for each type it is
used with, so mistakes inside one show up when it is called. Functions only: no generic
structs, and a generic function can't be passed as a value.

`lib/list.ari` has `map`, `filter`, `reduce` and `index_of`.

## Projects and packages
    aris new myapp                                  create a project
    aris add NAME https://github.com/USER/REPO      add a package (needs git)
    aris install                                    fetch everything in aris.deps

A package is a git repository with a `lib.ari` at its top. Use it with `import "pkg/NAME"`,
and run `aris` from the project folder. All names are shared, so prefix your package's
functions. There is no central registry and no version lock; a tag can be given to `aris add`.
A package's code can read and write your files when run, so only add ones you trust.

## Modules
    import "enemies.ari" as en
    let e: en.Enemy = en.spawn(3)

With `as`, the file's functions, structs, enums and unindented globals are only reachable
through the prefix, so names can't clash. Call them as `en.f(x)`, not `x.f()`. Files that
this file imports without `as` are still shared by everyone. A plain `import` works as before.

## Multiple return values
    fn spawn_point() -> (float, float) return 1.0, 2.0 end
    let x, y = spawn_point()

Use `var a, b = ...` to reassign them later. Each call allocates a small object.

## Names
Only keywords and type names are reserved. Your functions and variables can reuse built-in
names such as `wait` or `len`; your function then replaces the built-in in the whole program
(modules imported with `as` keep theirs to themselves).

## More built-ins
`clamp(x, low, high)`, `lerp(a, b, t)`, `parse_int(s, fallback)`, `parse_float(s, fallback)`,
`rgb(r, g, b)`.

## Operators and literals (0.8)
`^` is power (int stays int; a float on either side gives float). Bit operators work on int:
`& | << >>`, `~` between two values is xor and `~x` is not. `>>` shifts in zeros.
Numbers can be `1_000`, `0xFF` or `1e6`. Block comments are `--[[ ... ]]`.

## Printing and comparing
`print` and `str` work on lists, maps, structs and tuples. `==` and `~=` compare their
contents. Very deep or self-containing values are cut off with `...` when printed, and
comparing them can stop the program.

## Maps and loops
Map keys can be `string` or `int`: `var m: {int: string} = {}`.

    for k, v in m do ... end          -- map keys and values
    for k in m do ... end             -- map keys
    for i, item in xs do ... end      -- position and item

## More built-ins (0.8)
| Call | Does |
|---|---|
| `insert(list, i, v)` / `remove_at(list, i)` | add or take out at position i |
| `slice(list, i, j)` | copy of items i through j |
| `contains(list_or_string, v)` | true or false |
| `get(map, key, fallback)` | value, or the fallback if the key is missing |
| `ord(s)` / `chr(n)` | first byte as a number, and back |
| `list_dir(path)` | sorted names in a folder |
| `read_bytes(path)` / `write_bytes(path, list)` | binary files as `[int]` |
| `run(program, args)` | `(exit code, output)`; no shell is involved |
| `input_ready()` | is input waiting, so `read_line` won't pause |

`lib/http.ari` has `get` and `post` and needs `curl` installed.
