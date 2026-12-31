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
`x.f(a)` means `f(x, a)`. Anonymous functions cannot use the surrounding function's locals.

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

## Errors
```lua
try
  error("out of honey")
catch problem
  print("recovered:", problem)
end
```
`try` catches `error()` and runtime errors such as a bad index or missing file.

## Modules and packages
`import "other.ari"` shares its names. `import "other.ari" as o` keeps them behind `o.`.
A package is a git repository with a `lib.ari`; use `import "pkg/NAME"`.
There is no version lock, and a package's code can do anything your program can.

## Names
Keywords and type names are reserved. Other built-in names can be reused; your definition wins.
