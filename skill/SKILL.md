---
name: aristaeus
description: Write, run, debug and explain programs in Aristaeus 0.15, the user's own typed, Luau-style language (.ari files) that compiles to native code through C. Use whenever the user mentions Aristaeus or .ari files, asks for code "in my language", or wants to change the Aristaeus compiler.
---

# Aristaeus 0.15

A typed language for apps, command line tools, servers, data tools and games.
**It looks like Luau but is not Luau.** Use the sheet below. For anything it leaves out, read
`references/LANGUAGE.md`, `STDLIB.md`, `C.md` or `GRAPHICS.md`. The docs and `compiler/` are the
truth for this version; if anything else disagrees, check the source.

## Habits from Lua that fail here
| Not this | This |
|---|---|
| `local x = 1` | `let x = 1` (fixed) or `var x = 1` (can change) |
| `function f(a)` | `fn f(a: int) -> int` (types required, `fn` only at top level) |
| `nil` | `Option<T>`: `Option.Some(v)`, `Option.None` |
| `!=` | `~=` |
| `#xs`, `xs[#xs + 1] = v` | `len(xs)`, `push(xs, v)` |
| `"n = " .. n` | `"n = " .. str(n)` or `` `n = {n}` `` |
| `'text'` | `"text"` |
| `ipairs`, `pairs` | `for i, x in xs`, `for k, v in m` |
| `obj:method()` | `obj.method()`, which means `method(obj)` |
| `pcall` | `try ... catch e ... end` |
| `{}` as a list | `[]` is a list, `{}` is a map |
| `if x then` on a non-bool | conditions must be `bool` |

## Cheat sheet
```lua
-- values
let name = "Bee"
var count = 0
count += 1                              -- also -= *= /= ..=
var xs: [int] = []                      -- empty lists and maps need a type
var ages: {string: int} = {}            -- keys are string or int
push(xs, 5)
ages["Ann"] = 30
print(name, count, xs[1], ages["Ann"])  -- lists and strings start at 1
print(7 / 2, 7 // 2, 7 % 2, 2 ^ 10)     -- 3.5 3 1 1024  ( / is always float )
print(to_float(count) * 1.5, to_int(2.9), parse_int("x", -1))
```
```lua
-- control flow
let xs = [3, 1, 2]
for i = 1, 3 do print(i) end            -- inclusive; for i = 3, 1, -1 counts down
for x in xs do if x == 1 then continue end print(x) end
for i, x in xs do print(i, x) end
var n = 10
while n > 0 do n -= 3 end
if n > 0 then print("a") elseif n == 0 then print("b") else print("c") end
```
```lua
-- functions, multiple returns, closures, generics
fn divmod(a: int, b: int) -> (int, int) return a // b, a % b end
let q, r = divmod(17, 5)
fn apply<T, U>(x: T, f: fn(T) -> U) -> U return f(x) end
let base = 10
print(q, r, apply(2, fn(n: int) -> int return n + base end))
```
A closure copies the values it captures and can't reassign them; share a list or struct to keep
state. A function sees only the globals declared above it.

```lua
-- structs and enums
struct Player
  name: string
  hp: int
end
enum Shape
  Circle(float),
  Rect(float, float),
  Empty
end
fn area(s: Shape) -> float
  match s                               -- must cover every case, or have else
  case Shape.Circle(r) then return 3.14159 * r ^ 2
  case Shape.Rect(w, h) then return w * h
  case Shape.Empty then return 0.0
  end
end
let p = Player("Ann", 100)              -- fields in order
p.hp -= 5                               -- structs, lists and maps are shared, not copied
print(p, area(Shape.Rect(2, 3)))
```
```lua
-- errors and optional values
fn first_even(xs: [int]) -> Option<int>
  for x in xs do if x % 2 == 0 then return Option.Some(x) end end
  return Option.None
end
match first_even([1, 4])
case Option.Some(n) then print(n)
case Option.None then print("none")
end
try
  error("out of honey")
catch e                                 -- e is a string
  print(e)
end
```

## Built-ins
- Output and input: `print` `read_line` `input_ready`
- Convert: `str` `float_text` (full precision) `to_int` `to_float` `parse_int(s, fallback)` `parse_float(s, fallback)` `ord` `chr`
- Text: `len` `split(s, sep)` `join(list, sep)` `trim` `upper` `lower` `find(s, t)` (0 if absent)
  `replace(s, a, b)` `substring(s, first, last)` `starts_with` `ends_with` `contains`
- Lists: `push` `pop` `insert(xs, i, v)` `remove_at(xs, i)` `slice(xs, first, last)` `contains`
  `sort(xs)` for numbers or strings, `sort(xs, fn(a: T, b: T) -> bool ... end)` for anything (true
  when `a` goes first, stable), `reverse`. Both change the list and return nothing.
- Maps: `has(m, k)` `get(m, k, fallback)` `remove(m, k)` `keys(m)` `len`
- Math: `abs` `min` `max` `clamp` `lerp` `sqrt` `pow` `sin` `cos` `atan2` `floor` `ceil` `round`
  `random(lo, hi)` `secure_random(lo, hi)`
- Files: `read_file` `write_file(path, text)` `append_file` `file_exists` `list_dir`
  `read_bytes` `write_bytes`
- System: `args` `env` `exit` `run(program, [args]) -> (code, output)` `clock_seconds`
  `wait(seconds)` `spawn(fn() -> string) -> task` `await(task) -> string`

## Standard libraries
Importable from any folder. Use `as name` so their functions can't clash with yours.

| Import | Gives |
|---|---|
| `std/json.ari` | `parse(text) -> Value` (strict, raises), `stringify(v)`; `Value` is `Null`, `Bool(bool)`, `Num(float)`, `Text(string)`, `List([Value])`, `Object({string: Value})` |
| `std/http.ari` | `get(url) -> (status, body)`, `post(url, content_type, data) -> (status, body)`; needs `curl` |
| `std/sqlite.ari` | `open(path) -> ptr`, `query(db, sql, [params]) -> [[string]]`, `query_typed(...) -> [[SqlValue]]` (`Null`, `Int`, `Float`, `Text`), `close(db)`; needs `libsqlite3-dev` |
| `std/time.ari` | `now()`, `format(t, pattern)`, `format_utc`, `date_utc(t) -> Date`, `parse_utc(text) -> Option<int>` |
| `std/tcp.ari` | `listen(port)`, `listen_public`, `accept(server, ms) -> Option<int>`, `connect(host, port)`, `connect_timeout(host, port, ms)`, `receive(conn, ms) -> Got` (`Line(string)`, `Nothing`, `Closed`), `send_line(conn, text) -> bool`, `close` |
| `std/list.ari` | `map(xs, f)`, `filter(xs, f)`, `reduce(xs, start, f)`, `index_of(xs, v)` |
| `std/option.ari` | `or_else(o, fallback)`, `is_some(o)` |
| `std/utf8.ari` | `length(s)`, `chars(s)`, `sub(s, first, last)` count characters; `len` counts bytes |

```lua
import "std/json.ari" as json
import "std/http.ari" as http

fn fetch_name(url: string) -> string
  let status, body = http.get(url)      -- raises if there is no answer
  if status ~= 200 then error(`HTTP {status}`) end
  match json.parse(body)
  case json.Value.Object(fields) then
    match fields["name"]
    case json.Value.Text(s) then return s
    case json.Value.Null, json.Value.Bool, json.Value.Num, json.Value.List, json.Value.Object then return ""
    end
  case json.Value.Null, json.Value.Bool, json.Value.Num, json.Value.List, json.Value.Text then return ""
  end
end
```

## Calling C
```lua
extern "math.h" fn cbrt(x: float) -> float
extern "shim.c" fn sum(xs: [int]) -> int            -- C gets: long long *xs, long long n
-- C gets: count, void (*f)(void *, long long), void *data. "scoped": C does not keep f
extern "shim.c" fn each(count: int, f: scoped fn(int))
each(3, fn(i: int) print(i) end)
```
Read `references/C.md` before writing the C side.

## Test what you write
Copy `compiler/` to a writable folder, then:

    sh build.sh
    ./aris check program.ari --json
    ./aris run program.ari

If you can't run code, say the program is untested. Graphics have only been tested against a
stand-in for raylib, never a real window, so say graphics are unverified.

## Changing the compiler
Read `references/DEVELOPERS.md`, edit `compiler/src/`, add a test to `tests.sh`, run
`sh tests.sh`, and tell the user which files to replace. The user or another AI may have changed
their copy: ask for their current source, and say so before anything would overwrite changes.
If a program only needs something from C, write a library with `extern` instead.

## Not there yet
Classes, nil, shared-memory threads, TLS servers, regular expressions, a sandbox for packages,
native Windows (use WSL), lighting and shadows.
