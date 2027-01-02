# Language reference

## Basics
```lua
-- a comment
--[[ a block comment ]]
let name = "Bee"                 -- cannot be reassigned
var count = 0                    -- can be
count += 1                       -- also -= *= /= ..=
var empty: [int] = []            -- empty lists and maps need a type
print(name, count, len(empty))
```

## Types
| Type | Notes |
|---|---|
| `int` | 64-bit; overflow is an error. `42`, `1_000`, `0xFF` |
| `float` | `2.5`, `1e6`. An int is accepted where a float is wanted |
| `bool` | `true`, `false` |
| `string` | bytes; `s[1]` is the first |
| `[T]` | list, counted from 1 |
| `{string: T}`, `{int: T}` | map |
| `(A, B)` | several values |
| `fn(A) -> B` | function |
| `ptr` | a pointer owned by C code |

Lists, maps and structs are shared, not copied, when passed around.

## Operators
`+ - * ^` keep ints as ints. `/` always gives a float. `//` and `%` are int only and round down.
`..` joins strings. `== ~= < > <= >=`; `==` compares contents of lists, maps and structs.
`and or not` take bools. Bits: `& | << >>`, `a ~ b` is xor, `~a` is not.

## Strings
Escapes: `\n \t \r \" \\`. Backticks interpolate:
```lua
let jars = 3
print(`{jars} jars, {jars * 2} lids`)
```

## Control flow
```lua
let xs = [5, 6]
let ages = {"Ann": 30}
if len(xs) > 1 then print("many") elseif len(xs) == 1 then print("one") else print("none") end
for i = 1, 3 do print(i) end
for i = 10, 1, -3 do print(i) end
for x in xs do print(x) end
for i, x in xs do print(i, x) end
for k, v in ages do print(k, v) end
var n = 0
while n < 3 do n += 1 end       -- break and continue work in loops
```

## Functions
Parameter and return types are written out. Functions can be declared in any order.
A function sees globals declared above it.
```lua
fn divide(a: int, b: int) -> (int, int)
  return a // b, a % b
end
let q, r = divide(17, 5)

fn twice(f: fn(int) -> int, x: int) -> int return f(f(x)) end
print(q, r, twice(fn(n: int) -> int return n * 3 end, 2))
```
`x.f(a)` means `f(x, a)`.

## Closures
An anonymous function can use the variables around it. It takes a copy of each value when it
is created. Lists, maps and structs are shared, so changes to their contents are visible on
both sides. A captured variable cannot be reassigned inside the function.
```lua
fn adder(n: int) -> fn(int) -> int
  return fn(x: int) -> int return x + n end
end
let add5 = adder(5)

var total = [0]
let record = fn(v: int) total[1] += v end
record(add5(1))
record(10)
print(total[1])                  -- 16
```

## Structs
```lua
struct Player
  name: string
  hp: int
end
let p = Player("Ann", 100)
p.hp -= 5
print(p)                         -- Player(name: "Ann", hp: 95)
```

## Enums and match
A case can carry data. `match` must cover every case or have `else`. `_` ignores a value.
```lua
enum Shape
  Circle(float),
  Rect(float, float),
  Nothing
end

fn area(s: Shape) -> float
  match s
  case Shape.Circle(r) then return 3.14159 * r ^ 2
  case Shape.Rect(w, h) then return w * h
  case Shape.Nothing then return 0.0
  end
end
print(area(Shape.Rect(2, 3)))
```
`match` also works on `int` and `string`, where `else` is required.

## Optional values
`Option<T>` is built in: `Option.Some(value)` or `Option.None`. There is no nil.
```lua
fn find_even(xs: [int]) -> Option<int>
  for x in xs do
    if x % 2 == 0 then return Option.Some(x) end
  end
  return Option.None
end

match find_even([1, 3, 4])
case Option.Some(n) then print("found", n)
case Option.None then print("nothing")
end
```

## Generics
Functions, structs and enums can take type names.
```lua
struct Stack<T>
  items: [T]
end
fn add<T>(s: Stack<T>, v: T) push(s.items, v) end

let s: Stack<int> = Stack([])
add(s, 7)

enum Tree<T> Leaf, Node(Tree<T>, T, Tree<T>) end
fn size<T>(t: Tree<T>) -> int
  match t
  case Tree.Leaf then return 0
  case Tree.Node(a, _, b) then return size(a) + 1 + size(b)
  end
end
let t: Tree<int> = Tree.Node(Tree.Leaf, 1, Tree.Leaf)
print(s.items, size(t))
```
Type arguments are inferred from values. When there is nothing to infer from (`Option.None`,
`Stack([])`), give the variable a type. A generic function is checked when it is used.

## Compile errors
Errors are reported together (up to 20). After a syntax error, checking resumes at the next
unindented `fn`, `struct` or `enum`, so one syntax error is reported per block.
With `--json`, each error is one line.

## Errors
```lua
try
  error("out of honey")
catch problem
  print("recovered:", problem)
end
```
`try` catches `error()` and runtime errors such as a bad index or missing file.
An error that nothing catches stops the program and lists the lines that called the failing
function. The list does not cross into a task started with `spawn`.

## Modules and packages
`import "other.ari"` shares its names. `import "other.ari" as o` keeps them behind `o.`.
Paths are relative to the importing file. `import "std/json.ari" as json` loads a library that is
built into `aris` (see [STDLIB.md](STDLIB.md)). For a folder of your own called `std`, write
`"./std/file.ari"`.
A package is a git repository with a `lib.ari`; use `import "pkg/NAME"`.
`aris.lock` pins exact commits (`aris update` refreshes them). To change a tag, edit
`aris.deps` and run `aris install`. A package's code can do anything your program can.

## Names
Keywords and type names are reserved. Other built-in names can be reused; your definition wins.

## Limits
8,192 functions, 4,096 globals, 8,192 types, 1,024 files, 128 fields or enum cases per type,
16 parameters per function (including C functions), 8 values returned or carried by an enum case,
4 type names per generic, 8,192 anonymous functions, 2,048 C functions, 128 linked libraries,
128 C files, 256 tasks waiting to be awaited, 62 arguments to `run`, 400 levels of nesting.

## Performance notes
Removing a map key takes constant time on average, and maps keep insertion order.
`s ..= x` in a loop is fast when nothing else reads `s` inside that loop. Reading `s` there,
or putting a `try` inside the loop, copies the string on each append; for large text,
collect the pieces in a list and `join` them.

## Tasks
`spawn(f)` starts a `fn() -> string` in a separate process and `await(task)` returns its result.
Tasks run at the same time on separate cores. Each gets a copy of the program's memory, so
changes it makes are not seen by anyone else: send results back in the string (JSON works well).
An error inside a task is raised by `await`. Await every task. Linux, macOS and WSL only.
```lua
fn job(n: int) -> fn() -> string
  return fn() -> string
    var total = 0
    for i = 1, n do total += i end
    return str(total)
  end
end
let a = spawn(job(1000000))
let b = spawn(job(2000000))
print(await(a), await(b))
```

## Calling C
`link` and `extern` call C libraries, pass them lists and take callbacks. See [C.md](C.md).
