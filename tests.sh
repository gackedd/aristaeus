#!/bin/sh
# Run from this folder: sh tests.sh
sh build.sh || exit 1
command -v timeout >/dev/null 2>&1 || timeout() { shift; "$@"; }   # macOS has no timeout
T=$(mktemp -d); pass=0; fail=0
t() { printf '%b\n' "$2" > "$T/t.ari"; got=$(timeout 60 ./aris run "$T/t.ari" 2>&1 | tr "\n" " ")
  case "$got" in *"$1"*) pass=$((pass+1));; *) fail=$((fail+1)); echo "FAIL want [$1] got [$got] for: $2";; esac; }
t '3.5' 'print(7 / 2)'
t '-4' 'print(-7 // 2)'
t 'a"b' 'print("a\\"b")'
t 'only works on int' 'print(7.0 // 2)'
t 'divide by zero' 'print(1 / 0)'
t 'assigned value must be int' 'var x = 1\nx = "hi"'
t 'assigned value must be int' 'var x = 1\nx = 2.5'
t "can't be reassigned" 'let x = 1\nx = 2'
t 'not declared' 'if true then let y = 1 end\nprint(y)'
t '2 1' 'let x = 1\nif true then let x = x + 1\nprint(x, 1) end'
t 'already declared' 'let x = 1\nlet x = 2'
t 'true' 'fn even(n: int) -> bool\nif n == 0 then return true end\nreturn odd(n-1)\nend\nfn odd(n: int) -> bool\nif n == 0 then return false end\nreturn even(n-1)\nend\nprint(even(10))'
t 'without returning' 'fn f(n: int) -> int\nif n > 0 then return 1 end\nend'
t 'before a global' 'f()\nlet s = "x"\nfn f() print(s) end'
t 'index out of range' 'let a = [1]\nprint(a[2])'
t 'integer overflow' 'print(9223372036854775807 + 1)'
t 'condition must be bool' 'if 1 then end'
t 'takes 1' 'fn f(a: int) end\nf()'
t 'false' 'var a: [int] = []\nprint(len(a) > 0 and a[1] == 1)'
t '5.0' 'print(10 / 2)'
t '[1]' 'print([1])'
t '7 Ann' 'struct P\nname: string\nhp: int\nend\nlet p = P("Ann", 10)\np.hp = p.hp - 3\nprint(p.hp, p.name)'
t '2' 'struct N\nkids: [N]\nend\nlet r = N([])\npush(r.kids, N([]))\npush(r.kids, N([]))\nprint(len(r.kids))'
t "no field 'x'" 'struct P\na: int\nend\nprint(P(1).x)'
export ARIS_GC_STRESS=1
t 'item1 item200 200' 'struct B\ns: string\nend\nvar xs: [B] = []\nfn mk(i: int) -> B return B("item" .. str(i)) end\nfor i = 1, 200 do push(xs, mk(i)) end\nprint(xs[1].s, xs[200].s, len(xs))'
t 'abababab ab' 'fn grow(s: string, n: int) -> string\nif n == 0 then return s end\nlet keep = [s .. ""]\nreturn grow(s .. "ab", n - 1) .. "" .. keep[1] .. ""\nend\nvar r = grow("", 4)\nprint(r[1] .. r[2] .. r[3] .. r[4] .. r[5] .. r[6] .. r[7] .. r[8], r[9] .. r[10])'
unset ARIS_GC_STRESS
t '2 3 false 1' 'var m = {"a": 1}\nm["b"] = 2\nm["b"] = m["b"] + 1\nremove(m, "a")\nprint(len(keys(m)) + 1, m["b"], has(m, "a"), len(m))'
t 'key not in map' 'let m: {string: int} = {}\nprint(m["z"])'
printf 'fn twice(n: int) -> int return n * 2 end\n' > "$T/lib.ari"
t '42' 'import "lib.ari"\nimport "lib.ari"\nprint(twice(21))'
printf '\nprint(oops)\n' > "$T/broken.ari"
t 'broken.ari:2' 'import "broken.ari"'
t 'hi there' "write_file(\"$T/f\", \"hi\")\nappend_file(\"$T/f\", \" there\")\nprint(read_file(\"$T/f\"))"
t "can't open file" 'print(read_file("/no/such"))'
export ARIS_GC_STRESS=1
t '300 v7 v300' 'var m: {string: string} = {}\nfor i = 1, 300 do m["k" .. str(i)] = "v" .. str(i) end\nprint(len(m), m["k7"], m["k300"])'
unset ARIS_GC_STRESS
t 'true 5' 'let r = random(1, 6)\nprint(r >= 1 and r <= 6, random(5, 5))'
t 'a|b|c 3 B' 'let p = "a,b,c".split(",")\nprint(p.join("|"), len(p), p[2].upper())'
t 'hi Bo, 4!' 'let n = "Bo"\nprint(`hi {n}, {2 + 2}!`)'
t '12 [ab]' 'var x = 5\nx += 1\nx *= 2\nvar s = "a"\ns ..= "b"\nprint(x, `[{s}]`)'
t '1 3 9 2.5 7' 'var a = [3, 9, 1]\na.sort()\nprint(a[1], a[2], a[3], max(2.5, 1), abs(-7))'
t 'x-y 2 lo true' 'print(replace("x y", " ", "-"), find("hello", "el"), substring("hello", 4, 5), starts_with("abc", "a"))'
t '[2, 5] 1 12 3' 'var a = [1, 5]\nvar n = [0]\nfn f() -> int\n n[1] += 1\n return 1\nend\na[f()] += 1\nlet keys_ = ["x"]\nvar m = {"x": 2}\nm[keys_[1]] += 10\nstruct P v: int end\nlet ps = [P(1)]\nps[f() - 0].v += 2\nprint(a, n[1] - 1, m["x"], ps[1].v)'
printf 'print(args().join("+"))\n' > "$T/a.ari"
if [ "$(./aris run "$T/a.ari" one two)" = "one+two" ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL args"; fi
# error handling
t 'caught: boom 1' 'try error("boom") print("no") catch e print("caught:", e, 1) end'
t "can't open file" 'try print(read_file("/no/such")) catch e print(e) end'
t '1 2 3 divide by zero' 'var n = 0\ntry\n n = 1\n n = 2\n n = 3\n print(1 // 0)\ncatch e\n print(1, 2, n, e)\nend'
t 'inner outer' 'try\n try error("inner") catch a print(a)\n error("outer") end\ncatch b print(b) end'
t '10 late' 'fn f(i: int) -> int\n try return i catch e return 0 end\nend\nvar s = 0\nfor i = 1, 4 do s += f(i) end\nfor i = 1, 3 do\n try continue catch e end\nend\ntry error("late") catch e print(s, e) end'
t 'runtime error' 'fn f() try return catch e end end\nf()\nfor i = 1, 1 do try break catch e end end\nerror("x")'
t 'deep 100' 'fn d(n: int) d(n + 1) end\nfor i = 1, 100 do try d(0) catch e end end\ntry d(0) catch e print("deep", 100) end'
# enums and match
t 'Green go 2' 'enum Light Red, Green end\nlet l = Light.Green\nmatch l\ncase Light.Red then print("stop")\ncase Light.Green then print(l, "go", 2)\nend'
t 'match is missing Light.Green' 'enum Light Red, Green end\nmatch Light.Red case Light.Red then end'
t 'needs an else' 'match 3 case 1 then end'
t 'small other Red' 'enum C Red end\nfor i = 1, 2 do match i case 1, 5 then print("small") else print("other", str(C.Red)) end end'
# function values
t '6 10 7' 'fn double(x: int) -> int return x * 2 end\nfn apply(f: fn(int) -> int, x: int) -> int return f(x) end\nlet g = double\nprint(apply(g, 3), apply(fn(x: int) -> int return x + 5 end, 5), 7)' 
t '6 10 done' 'struct B act: fn(int) -> int end\nfn double(x: int) -> int return x * 2 end\nlet b = B(double)\nvar fs: [fn()] = [fn() print("done") end]\nlet h = fs[1]\nprint(b.act(3), b.act(5))\nh()'
t 'not declared' 'let f = fn() print(s) end\nlet s = "x"'
t 'not declared' 'fn p() print(s) end\nlet g = p\nlet s = "x"'
t '1' 'fn m() let y = 1\nlet f = fn() print(y) end\nf() end\nm()'
# generics
t 'a 1 [2, 4] 3' 'fn first<T>(xs: [T]) -> T return xs[1] end\nfn map<T, U>(xs: [T], f: fn(T) -> U) -> [U]\n var out: [U] = []\n for x in xs do push(out, f(x)) end\n return out\nend\nlet d = map([1, 2], fn(x: int) -> int return x * 2 end)\nprint(first(["a"]), first([1]), `[{d[1]}, {d[2]}]`, len(map(["abc"], fn(s: string) -> int return len(s) end)) + 2)'
t 'argument must be T' 'fn same<T>(a: T, b: T) -> T return a end\nsame(1, "a")'
t "can't tell" 'fn f<T>() end\nf()'
t 'before a global' 'run()\nlet s = "x"\nfn run() let f = show\nf() end\nfn show() print(s) end'
# projects and packages, using local git repositories as the source
ARIS="$PWD/aris"
G() { git -c user.email=t@t -c user.name=t "$@"; }
if (cd "$T" && mkdir lib2 && cd lib2 && git init -q && echo 'fn shout(s: string) -> string return upper(s) end' > lib.ari && G add . && G commit -qm one && cd .. \
    && "$ARIS" new app >/dev/null && cd app && "$ARIS" add loud "$T/lib2" >/dev/null && printf 'import "pkg/loud"\nprint(shout("ok"))\n' > main.ari \
    && [ "$("$ARIS" run main.ari)" = OK ] && grep -q "^loud " aris.lock \
    && (cd ../lib2 && echo 'fn shout(s: string) -> string return "changed" end' > lib.ari && G commit -qam two) \
    && rm -rf aris_packages && "$ARIS" install >/dev/null && [ "$("$ARIS" run main.ari)" = OK ] \
    && "$ARIS" update >/dev/null && [ "$("$ARIS" run main.ari)" = changed ] \
    && ! "$ARIS" add loud "$T/lib" >/dev/null 2>&1)
then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL packages"; fi
# namespaces
printf 'let size = 2\nstruct Box\n  size: int\nend\nenum Hue Red, Blue end\nfn part(n: int) -> int return n * size end\nfn make() -> Box return Box(part(5)) end\nfn twice(n: int) -> int return n.part() end\n' > "$T/shapes.ari"
t '10 6 1 Blue 8' 'import "shapes.ari" as s\nfn part() -> int return 1 end\nlet b: s.Box = s.make()\nprint(b.size, s.part(3), part(), s.Hue.Blue, s.twice(4))'
t 'not declared' 'import "shapes.ari" as s\nprint(size)'
# built-in names can be reused
t '7 mine 3' 'fn wait(n: int) -> int return n + 1 end\nfn print_it() let len = 3\nprint(wait(6), "mine", len) end\nprint_it()'
t 'x=5' 'fn str(n: int) -> string return "no" end\nprint(`x={5}`)'
t 'shadow 2' 'fn part() -> int return 1 end\nfn f() let part = 2\nprint("shadow", part) end\nf()'
# multiple return values
t '3 4 ok 1 9' 'fn pt() -> (int, int) return 3, 4 end\nfn info() -> (string, bool) return "ok", true end\nfn swap<A, B>(a: A, b: B) -> (B, A) return b, a end\nlet x, y = pt()\nvar s, b = info()\nlet n, m = swap(9, 1)\nprint(x, y, s, n, m)'
t 'expected 3 values' 'fn pt() -> (int, int) return 1, 2 end\nlet a, b, c = pt()'
t 'returned value must be int' 'fn pt() -> (int, int) return 1, "a" end'
# library
t '10 2.5 5.0 42 -1 1.5 #ff8000' 'print(clamp(99, 0, 10), clamp(2.5, 0, 9), lerp(0, 10, 0.5), parse_int("42", -1), parse_int("4x", -1), parse_float("1.5", 0), rgb(255, 128, 0))'
# printing and comparing whole values
t '[1, 2] ["a"] {"k": 1.5} P(n: "x", kids: []) (3, true)' 'struct P n: string\n kids: [P] end\nfn two() -> (int, bool) return 3, true end\nlet t = two()\nprint([1, 2], ["a"], {"k": 1.5}, P("x", []), two())'
t 'true false true true' 'struct P a: int\n b: [string] end\nprint([1, 2] == [1, 2], P(1, ["x"]) == P(1, ["y"]), {1: [2]} == {1: [2]}, [[1]] ~= [[2]])'
# int keys and loops
t '20 0 2 [3, 7]' 'var m: {int: int} = {}\nm[7] = 10\nm[3] = 0\nm[7] += 10\nvar k = keys(m)\nsort(k)\nprint(m[7], get(m, 99, 0), len(m), k)'
t '1a 2b x=1 y=2 xy' 'for i, v in ["a", "b"] do print(`{i}{v}`) end\nlet m = {"x": 1, "y": 2}\nfor k, v in m do print(`{k}={v}`) end\nvar s = ""\nfor k in m do s ..= k end\nprint(s)'
# operators, literals, comments
t '1024 -4 512 2 7 5 -1 16 4 255 1000000.0 1000' '--[[ block\n comment ]]\nprint(2^10, -2^2, 2^3^2, 6 & 3, 6 | 3, 6 ~ 3, ~0, 1 << 4, 16 >> 2, 0xFF, 1e6, 1_000)'
t 'shift must be' 'print(1 << 64)'
t '5' 'fn f() -> int\n var i = 0\n while true do\n  i += 1\n  if i == 5 then return i end\n end\nend\nprint(f())'
t 'without returning' 'fn f() -> int while true do break end end'
# list helpers, characters, programs, bytes, folders
t '[0, 1, 2, 3] 1 [1, 2] true false true 98 c' 'var a = [1, 3]\ninsert(a, 2, 2)\ninsert(a, 1, 0)\ninsert(a, 5, 9)\nremove_at(a, 5)\nprint(a, remove_at([1, 2], 1), slice(a, 2, 3), a.contains(3), contains(a, 9), contains("abc", "bc"), ord("b"), chr(99))'
t 'index out of range' 'insert([1], 3, 1)'
t '0 hi' 'let code, text = run("echo", ["hi"])\nprint(code, trim(text))'
t '[0, 65, 255] ["b"]' "write_bytes(\"$T/bin\", [0, 65, 255])\nlet a = read_bytes(\"$T/bin\")\nlet c, o = run(\"mkdir\", [\"-p\", \"$T/d\"])\nwrite_file(\"$T/d/b\", \"\")\nprint(a, list_dir(\"$T/d\"))"
t '200000' 'var s = "ab"\nfor i = 1, 17 do s ..= s end\nvar n = 0\nfor i = 1, 200000 do if s[i] == "a" or s[i] == "b" then n += 1 end end\nprint(n)'
export ARIS_GC_STRESS=1
t '{1: ["v1"], 2: ["v2"]} true' 'var m: {int: [string]} = {}\nfor i = 1, 2 do m[i] = ["v" .. str(i)] end\nprint(m, str(m) == str(m))'
unset ARIS_GC_STRESS
# a whole program from a file: the output (newlines as spaces) must equal the expected text
same() { got=$(timeout 60 ./aris run "$3" 2>/dev/null | tr "\n" " "); if [ "$got" = "$2 " ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL $1: got [$got] want [$2]"; fi; }
all_output() { got=$(timeout 60 ./aris run "$3" 2>&1 | tr "\n" " "); if [ "$got" = "$2 " ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL $1: got [$got] want [$2]"; fi; }
# web library, against a server on this computer
if command -v curl >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1; then
cat > "$T/srv.py" <<'PY'
import http.server, sys
class H(http.server.BaseHTTPRequestHandler):
    def log_message(s, *a): pass
    def reply(s, code, body, extra=()):
        s.send_response(code)
        for k, v in extra: s.send_header(k, v)
        s.send_header('Content-Length', str(len(body))); s.end_headers(); s.wfile.write(body)
    def do_GET(s):
        if s.path == '/page': s.reply(200, b'served')
        elif s.path == '/lines': s.reply(200, b'a\nb\n')
        elif s.path == '/empty': s.reply(204, b'')
        elif s.path == '/fail': s.reply(500, b'boom')
        elif s.path == '/moved': s.reply(302, b'', [('Location', '/page')])
        elif s.path == '/tofile': s.reply(302, b'', [('Location', 'file://' + sys.argv[2])])
        else: s.reply(404, s.path.encode())
    def do_POST(s):
        s.reply(200, s.headers.get('Content-Type', '').encode() + b' ' + s.rfile.read(int(s.headers.get('Content-Length', 0))))
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H)
with open(sys.argv[1] + '.tmp', 'w') as f: f.write(str(srv.server_port))
import os; os.rename(sys.argv[1] + '.tmp', sys.argv[1]); srv.serve_forever()
PY
echo TOPSECRET > "$T/secret"
python3 "$T/srv.py" "$T/port" "$T/secret" & SRV=$!
for i in $(seq 100); do [ -f "$T/port" ] && break; sleep 0.1; done
U="http://127.0.0.1:$(cat "$T/port")"
cat > "$T/web.ari" <<ARI
import "std/http.ari" as http
let U = "$U"
fn show(path: string)
  let status, body = http.get(U .. path)
  print(status, "[" .. body .. "]")
end
show("/page")
show("/lines")
show("/empty")
show("/fail")
show("/moved")
show("/{1,2}")
let s, b = http.post(U, "text/plain", "@$T/secret")
print(s, contains(b, "TOPSECRET"), contains(b, "@"))
for bad in ["file://$T/secret", U .. "/tofile", "http://127.0.0.1:1/", "ftp://127.0.0.1/"] do
  try
    let x, y = http.get(bad)
    print("WRONG", x, y)
  catch e print("refused") end
end
try let x, y = http.post(U, "a\nX-Evil: 1", "") catch e print("no newline") end
ARI
same http "200 [served] 200 [a b ] 204 [] 500 [boom] 200 [served] 404 [/{1,2}] 200 false true refused refused refused refused no newline" "$T/web.ari"
kill $SRV; wait $SRV 2>/dev/null
else echo "skipped: web library tests need curl and python3"; fi
# enums with data, generic types, Option
t 'Circle(2.0) 12 Empty false true' 'enum S Circle(float), Rect(int, int), Empty end\nfn area(s: S) -> int\n match s\n case S.Circle(_) then return 0\n case S.Rect(w, h) then return w * h\n case S.Empty then return -1\n end\nend\nprint(S.Circle(2), area(S.Rect(3, 4)), S.Empty, S.Rect(1, 2) == S.Rect(1, 3), S.Empty == S.Empty)'
t 'Some(5) None 5 0 [Some("a"), None]' 'fn first<T>(xs: [T]) -> Option<T>\n if len(xs) == 0 then return Option.None end\n return Option.Some(xs[1])\nend\nfn or0(o: Option<int>) -> int\n match o\n case Option.Some(v) then return v\n case Option.None then return 0\n end\nend\nlet e: [int] = []\nlet xs: [Option<string>] = [Option.Some("a"), Option.None]\nprint(first([5]), first(e), or0(first([5])), or0(first(e)), xs)'
t '3 2 Stack<int>(items: [1, 2]) b' 'struct Stack<T> items: [T] end\nfn add<T>(s: Stack<T>, v: T) push(s.items, v) end\nfn top<T>(s: Stack<T>) -> T return s.items[len(s.items)] end\nlet a: Stack<int> = Stack([])\nadd(a, 1)\nadd(a, 2)\nlet b = Stack(["b"])\nprint(top(a) + 1, len(a.items), a, top(b))'
t '3' 'struct Node<T>\n value: T\n next: Option<Node<T>>\nend\nfn count<T>(n: Node<T>) -> int\n match n.next\n case Option.Some(m) then return 1 + count(m)\n case Option.None then return 1\n end\nend\nlet c: Node<int> = Node(3, Option.None)\nprint(count(Node(1, Option.Some(Node(2, Option.Some(c))))))'
t '1 x' 'struct Pair<A, B> a: A\n b: B end\nlet p: Option<Option<Pair<int, string>>> = Option.Some(Option.Some(Pair(1, "x")))\nmatch p\ncase Option.Some(q) then\n match q case Option.Some(r) then print(r.a, r.b) case Option.None then end\ncase Option.None then end'
t "can't tell what type" 'let x = Option.None'
t 'holds 2 value' 'enum E P(int, int) end\nmatch E.P(1, 2) case E.P(a) then end'
t 'value must be int' 'enum E P(int) end\nlet e = E.P("a")'
t 'nested too deeply' "print($(printf '(%.0s' $(seq 1 600))1)"
# JSON
cp lib/json.ari "$T/json.ari"
t '{"a":[1,true,null,"x\ny"]} é bad' 'import "json.ari" as json\nprint(json.stringify(json.parse("{ \\"a\\" : [1, true, null, \\"x\\\\ny\\"] }")))\nmatch json.parse("\\"\\\\u00e9\\"")\ncase json.Value.Text(s) then print(s)\ncase json.Value.Null, json.Value.Bool, json.Value.Num, json.Value.List, json.Value.Object then end\ntry let v = json.parse("[1,") catch e print(substring(e, 1, 3)) end'
# a hostile oversized message drops the connection instead of crashing the host
# every complete Aristaeus example in the docs must compile
awk -v d="$T" '/^```lua$/{n++; f=sprintf("%s/doc%d.ari", d, n); on=1; next} /^```$/{on=0} on{print > f}' docs/*.md $(ls README.md skill/SKILL.md ../SKILL.md 2>/dev/null)
for f in "$T"/doc*.ari; do [ -f "$f" ] || continue
  cp "$f" "$T/d.ari"
  if ./aris check "$T/d.ari" >/dev/null 2>&1; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL doc example: $(./aris check "$T/d.ari" 2>&1)"; head -5 "$f"; fi
done
# maps keep their order when entries are removed
t '[1, 3, 4, 2] {1: 1, 3: 3, 4: 4, 2: 20} 4 false' 'var m: {int: int} = {}\nfor i = 1, 4 do m[i] = i end\nremove(m, 2)\nm[2] = 20\nprint(keys(m), m, len(m), has(m, 9))'
t '1000 2001 3000 true' 'var m: {string: int} = {}\nfor i = 1, 3000 do m[str(i)] = i end\nfor i = 1, 2000 do remove(m, str(i)) end\nprint(len(m), keys(m)[1], m["3000"], m == m)'
# appending in loops, including every case where the shortcut must not apply
t 'xxx abab ab,abab, 12231 q1q2 zz' 'fn f() -> string\n var s = ""\n for i = 1, 3 do s ..= "x" end\n return s\nend\nvar g = ""\nvar n = 0\nwhile n < 2 do g ..= "ab" n += 1 end\nvar seen = ""\nvar h = ""\nfor i = 1, 2 do h ..= "ab" seen ..= h .. "," h ..= "" end\nvar p = ""\nfor i in [1, 2] do p ..= str(i) for j = 1, 1 do p ..= str(i + 1) end if i == 2 then p ..= "1" end end\nvar q = ""\nfn peek() -> string return q end\nvar r = ""\nfor i = 1, 2 do q ..= "q" .. str(i) r = peek() end\nvar z = ""\nfor i = 1, 2 do var inner = "" inner ..= "z" z ..= inner end\nprint(f(), g, seen, p, r, z)'
# every checking error is reported, not only the first
t "$T/t.ari:1: error: initial value must be int, but got string $T/t.ari:3: error: 'nope' is not declared here $T/t.ari:5: error: return value" 'let a: int = "x"\nprint(a)\nprint(nope)\nfn f() -> int\n return "s"\nend'
# closures
t '[3, 4] 15 111' 'fn keep<T>(xs: [T], f: fn(T) -> bool) -> [T]\n var out: [T] = []\n for x in xs do if f(x) then push(out, x) end end\n return out\nend\nfn run() \n let low = 2\n var total = [0]\n let big = keep([1, 2, 3, 4], fn(x: int) -> bool return x > low end)\n let add = fn(n: int) total[1] += n end\n add(5) add(10)\n let a = 100\n let nest = fn() -> int\n  let b = 10\n  let inner = fn() -> int return a + b + 1 end\n  return inner()\n end\n print(big, total[1], nest())\nend\nrun()'
t '11 13' 'fn adder(n: int) -> fn(int) -> int return fn(x: int) -> int return x + n end end\nvar fs: [fn(int) -> int] = []\nfor i = 1, 3 do push(fs, adder(i)) end\nlet one = fs[1]\nlet three = fs[3]\nprint(one(10), three(10))'
t 'captured by value' 'fn f() var n = 0\n let g = fn() n += 1 end\n g() end'
t 'a a 1' 'fn make<T>(v: T) -> fn() -> T return fn() -> T return v end end\nlet s = make("a")\nlet n = make(1)\nprint(s(), s(), n())'
export ARIS_GC_STRESS=1
t 'k3 k3!' 'fn make(n: int) -> fn(string) -> string\n let name = "k" .. str(n)\n return fn(end_: string) -> string return name .. end_ end\nend\nlet f = make(3)\nvar junk: [string] = []\nfor i = 1, 50 do push(junk, "x" .. str(i)) end\nprint(f(""), f("!"))'
unset ARIS_GC_STRESS
# well past the old limits on functions and globals
{ for i in $(seq 1 1500); do printf 'let g%s = %s\nfn f%s() -> int return g%s end\n' $i $i $i $i; done; echo 'print(f1500() + f1())'; } > "$T/big.ari"
if [ "$(./aris run "$T/big.ari" 2>&1)" = 1501 ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL big program"; fi
# the reported bugs
t 'loop ran 2 2' 'var n = 0\nfor i = 9223372036854775806, 9223372036854775807 do n += 1 end\nvar m = 0\nfor i = -9223372036854775807, -9223372036854775807 - 1, -1 do m += 1 end\nprint("loop ran", n, m)'
printf '\000' > "$T/zero"
t 'done 0 file is not text' "var e_ = \"\"\nfor i = 1, 2000 do try let x = read_file(\"$T/zero\") catch e e_ = e end end\nprint(\"done\", read_bytes(\"$T/zero\")[1], e_)"
t "can't read file" 'print(len(read_bytes(".")))'
t 'output is not text' 'let c, o = run("printf", ["ab\\\\0cd"])'
t '0 [97, 0, 98]' 'let c, o = run_bytes("printf", ["a\\\\0b"])\nprint(c, o)'
# a try must not change what an appending loop produces, including when an error interrupts it
t 'aaa boom xx xx' 'var g = ""\nfn f() for i = 1, 5 do g ..= "x" if i == 2 then error("boom") end end end\nfn h() -> string\n var s = ""\n try for i = 1, 9 do s ..= "a" if i == 3 then error("boom") end end catch e return s .. " " .. e end\n return s\nend\nvar local_ = ""\ntry f() catch e end\ntry for i = 1, 4 do local_ ..= "x" if i == 2 then error("y") end end catch e end\nprint(h(), g, local_)'
t '50 true' 'for i = 1, 50 do let x = secure_random(1, 6) check x >= 1 and x <= 6 end\nprint(50, secure_random(7, 7) == 7)'
printf 'let a: int = ("x"\nfn f()\n  let = 2\nend\nfn g()\n  print(1 +)\nend\n' > "$T/syn.ari"
if [ "$(./aris check "$T/syn.ari" 2>&1 | grep -c error:)" -ge 3 ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL syntax errors: $(./aris check "$T/syn.ari" 2>&1)"; fi
# no operation on an unusual value may crash the compiler
cat > "$T/kinds" <<'ARI'
r
p
xs
m
o
e
f
3
"s"
[r]
ARI
printf 'fn t() -> (int, int) return 1, 2 end\nlet r = t()\nstruct P a: int end\nlet p = P(1)\nlet xs = [1]\nlet m = {"a": 1}\nlet o = Option.Some(1)\nenum E A end\nlet e = E.A\nlet f = t\n' > "$T/head"
crashed=""
while read -r v; do
  for use in "zzz($v)" "$v.zzz(1)" "print($v.x)" "$v.x = 1" "print($v[1])" "$v()" "$v += 1" "for q in $v do end" "match $v case 1 then end" "let a, b = $v" "print(len($v), $v + 1, $v == 1)" "sort($v)" "keys($v)" "P($v)" "E.A($v)"; do
    { cat "$T/head"; echo "$use"; } > "$T/k.ari"; ./aris check "$T/k.ari" >/dev/null 2>&1; [ $? -gt 1 ] && crashed="$crashed [$use]"
  done
done < "$T/kinds"
if [ -z "$crashed" ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL compiler crashed:$crashed"; fi
# package tags, failed updates, relative paths and edited files
if (cd "$T" && mkdir dep && cd dep && git init -q && echo 'fn v() -> int return 1 end' > lib.ari && G add . && G commit -qm a && G tag v1 \
    && echo 'fn v() -> int return 2 end' > lib.ari && G commit -qam b && G tag v2 && cd .. && "$ARIS" new proj >/dev/null && cd proj \
    && "$ARIS" add dep ../dep v1 >/dev/null && "$ARIS" install >/dev/null && printf 'import "pkg/dep"\nprint(v())\n' > main.ari && [ "$("$ARIS" run main.ari)" = 1 ] \
    && sed 's/ v1$/ v2/' aris.deps > d && mv d aris.deps && "$ARIS" install >/dev/null && [ "$("$ARIS" run main.ari)" = 2 ] \
    && mv ../dep ../dep.away && ! "$ARIS" update >/dev/null 2>&1 && [ "$("$ARIS" run main.ari)" = 2 ] && mv ../dep.away ../dep \
    && "$ARIS" update >/dev/null && echo 'fn v() -> int return 99 end' > aris_packages/dep/lib.ari && ! "$ARIS" install >/dev/null 2>&1 \
    && "$ARIS" update >/dev/null && echo x > aris_packages/dep/extra && ! "$ARIS" install >/dev/null 2>&1 \
    && rm -rf aris_packages && "$ARIS" install >/dev/null && [ "$("$ARIS" run main.ari)" = 2 ] && [ -z "$(ls -A aris_packages | grep new)" ])
then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL package tags and checks"; fi
# remembered hashes must not survive the memory they belonged to
export ARIS_GC_STRESS=1
t '400 400' 'var m: {string: int} = {}\nvar found = 0\nfor i = 1, 400 do\n m["k" .. str(i)] = i\n if has(m, "k" .. str(i)) and not has(m, "z" .. str(i)) and m["k" .. str(i)] == i then found += 1 end\nend\nprint(len(m), found)'
unset ARIS_GC_STRESS
# calling C: a system library, a linked library, and a C file of your own
t '3.0 5' 'extern "math.h" fn cbrt(x: float) -> float\nextern "stdlib.h" fn abs(x: int) -> int\nprint(cbrt(27), abs(-5))'
t 'true 5' 'link "z"\nextern "zlib.h" fn zlibVersion() -> string\nextern "string.h" fn strlen(s: string) -> int\nprint(len(zlibVersion()) > 0, strlen("hello"))'
printf '#include <stdlib.h>\nstatic int hits;\nvoid *box(long long v) { long long *p = malloc(8); *p = v; return p; }\nlong long unbox(void *p) { return *(long long *)p; }\nconst char *greet(const char *who) { hits++; return who; }\nconst char *nothing(void) { return 0; }\n' > "$T/mine.c"
t '42 bee false true' 'extern "mine.c" fn box(v: int) -> ptr\nextern "mine.c" fn unbox(p: ptr) -> int\nextern "mine.c" fn greet(who: string) -> string\nlet b = box(42)\nlet f = greet\nprint(unbox(b), f("bee"), is_null(b), is_null(null_ptr()))'
t 'returned no string' 'extern "mine.c" fn nothing() -> string\nprint(nothing())'
t 'C declaration failed' 'extern "math.h" fn no_such_function(x: int) -> int\nprint(no_such_function(1))'
t 'C functions take' 'struct P a: int end\nextern fn f(x: P)'
t 'bad library name' 'link "-evil"'
t 'bad header name' 'extern "a.h> int x;" fn f()'
cp lib/time.ari lib/time_shim.c lib/tcp.ari lib/tcp_shim.c lib/sqlite.ari lib/sqlite_shim.c "$T/"
t '2026-03-09 14:05 2026 1 true' 'import "time.ari" as time\nmatch time.parse_utc("2026-03-09 14:05:00")\ncase Option.Some(x) then\n print(time.format_utc(x, "%Y-%m-%d %H:%M"), time.date_utc(x).year, time.date_utc(x).weekday, time.parse_utc("nope") == Option.None)\ncase Option.None then end'
t 'hi there|yo closed' 'import "tcp.ari" as tcp\nlet s = tcp.listen(47555)\nlet a = tcp.connect("127.0.0.1", 47555)\nlet b = tcp.connect("127.0.0.1", 47555)\nfn text(g: tcp.Got) -> string\n match g\n case tcp.Got.Line(x) then return x\n case tcp.Got.Nothing then return "nothing"\n case tcp.Got.Closed then return "closed"\n end\nend\nvar got: [string] = []\ntcp.send_line(a, "hi there")\ntcp.send_line(b, "yo")\nfor i = 1, 2 do\n match tcp.accept(s, 1000)\n case Option.Some(c) then push(got, text(tcp.receive(c, 1000)))\n case Option.None then end\nend\nlet gone = tcp.connect("127.0.0.1", 47555)\nmatch tcp.accept(s, 1000)\ncase Option.Some(c) then\n tcp.close(gone)\n print(join(got, "|"), text(tcp.receive(c, 1000)))\ncase Option.None then end'
# SQLite, against the installed library
SQL=$(ldconfig -p 2>/dev/null | awk '/libsqlite3\.so\.0 /{print $NF; exit}')
if [ -f /usr/include/sqlite3.h ] || [ -n "$SQL" ]; then
  if [ ! -f /usr/include/sqlite3.h ]; then ln -sf "$SQL" "$T/libsqlite3.so"; export C_INCLUDE_PATH="$PWD/tests_c" LIBRARY_PATH="$T"; fi
  t 'Ann 1 O'"'"'Hara; drop table p 2 bad SQL' "import \"sqlite.ari\" as db\\nlet d = db.open(\"$T/t.db\")\\ndb.query(d, \"create table p (name text, n integer)\", [])\\ndb.query(d, \"insert into p values (?, ?)\", [\"Ann\", \"1\"])\\ndb.query(d, \"insert into p values (?, ?)\", [\"O'Hara; drop table p\", \"2\"])\\nfor r in db.query(d, \"select * from p order by n\", []) do print(r[1], r[2]) end\\ntry db.query(d, \"select 1; drop table p\", []) catch e print(substring(e, 1, 7)) end\\ndb.close(d)"
  t '[[Null, Text(""), Int(9007199254740993), Float(1.5), Text("t")]] ["", "", "9007199254740993", "1.5", "t"]' "import \"std/sqlite.ari\" as db\\nlet d = db.open(\":memory:\")\\nlet q = \"select null, '', 9007199254740993, 1.5, 't'\"\\nprint(db.query_typed(d, q, []), db.query(d, q, [])[1])\\ndb.close(d)"
  unset C_INCLUDE_PATH LIBRARY_PATH
fi
# a server that never accepts: once its queue is full, connecting must give up in time
if command -v python3 >/dev/null 2>&1 && [ "$(uname)" = Linux ]; then
  python3 -c 'import socket,time,sys,os
s=socket.socket();s.bind(("127.0.0.1",0));s.listen(0)
f=socket.socket();f.connect(s.getsockname())
open(sys.argv[1]+".tmp","w").write(str(s.getsockname()[1]));os.rename(sys.argv[1]+".tmp",sys.argv[1]);time.sleep(30)' "$T/full" & FULL=$!
  for i in $(seq 100); do [ -f "$T/full" ] && break; sleep 0.1; done
  t 'gave up true' "import \"std/tcp.ari\" as tcp\\nlet start = clock_seconds()\\ntry\\n  for i = 1, 3 do let c = tcp.connect_timeout(\"127.0.0.1\", $(cat "$T/full"), 300) end\\ncatch e print(\"gave up\", clock_seconds() - start < 5.0) end"
  kill $FULL; wait $FULL 2>/dev/null
fi
# tasks run side by side and hand back a string
t 'a1 a2 a3 caught: no such task 200000' 'fn job(i: int) -> fn() -> string return fn() -> string wait(0.2) return "a" .. str(i) end end\nlet start = clock_seconds()\nvar ts: [int] = []\nfor i = 1, 3 do push(ts, spawn(job(i))) end\nvar out: [string] = []\nfor h in ts do push(out, await(h)) end\ncheck clock_seconds() - start < 0.55\ntry print(await(ts[1])) catch e\n let big = spawn(fn() -> string\n  var s = ""\n  for i = 1, 200000 do s ..= "x" end\n  return s\n end)\n print(join(out, " "), "caught:", substring(e, 1, 12), len(await(big)))\nend'
t 'inside the task' 'let h = spawn(fn() -> string error("inside the task") return "" end)\nprint(await(h))'
# two players: a host in the background and a second program that joins it
cat > "$T/host.ari" <<'ARI'
net_host(47123)
var m = ""
while m == "" do
  wait(0.02)
  m = net_receive()
end
net_send("echo " .. m)
wait(0.5)
ARI
cat > "$T/join.ari" <<'ARI'
var ok = false
for i = 1, 200 do
  ok = net_join("127.0.0.1", 47123)
  if ok then break end
  wait(0.05)
end
check ok
net_send("hello")
var m = ""
while m == "" do
  wait(0.02)
  m = net_receive()
end
print(m)
ARI
./aris build "$T/host.ari" -o "$T/host" && ./aris build "$T/join.ari" -o "$T/join"
timeout 20 "$T/host" & got=$(timeout 20 "$T/join" 2>&1); wait
if [ "$got" = "echo hello" ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL networking: $got"; fi
# strict JSON
cat > "$T/strict.ari" <<'ARI'
import "std/json.ari" as json
var wrong: [string] = []
for t in ["[01]", "[+1]", "[.5]", "[1.]", "[-]", "[-01]", "[1e]", "[1e+]", "[1e999]", "[0x1]", "[Infinity]", "[1,]", "{\"a\":1,}", "[,1]",
    "\"\\ud800\"", "\"\\udc00\"", "\"\\ud800\\u0041\"", "\"\\ud800x\"", "\"\\ud800\\n\"", "\"\\u12\"", "\"\\u0000\"", "\"a\tb\"", "\"a\nb\"", "tru", ""] do
  try
    let v = json.parse(t)
    push(wrong, t)
  catch e end
end
var out: [string] = []
for t in ["0", "-0", "10", "-2.5", "1e3", "1E-2", "2e+2", "[ 1 , 2 ]", "{\"a\": {}}", "\"\\ud83d\\ude00\"", "\"\\u00e9\\/\""] do
  push(out, json.stringify(json.parse(t)))
end
print(len(wrong), join(wrong, " "))
print(join(out, " "))
ARI
same "strict json" '0  0 0 10 -2.5 1000 0.01 200 [1,2] {"a":{}} "😀" "é/"' "$T/strict.ari"
t 'no way to write' 'import "std/json.ari" as json\nprint(json.stringify(json.Value.Num(pow(10, 1000))))'
# built-in libraries import from any folder, including their C files
mkdir -p "$T/far/away/std"
printf 'fn mine() -> string return "mine" end\n' > "$T/far/away/std/own.ari"
cat > "$T/far/away/p.ari" <<'ARI'
import "std/json.ari" as json
import "std/time.ari" as time
import "std/time.ari" as clock
import "std/list.ari"
import "std/option.ari"
import "./std/own.ari"
print(json.stringify(json.parse("[1]")), time.format_utc(0, "%Y"), clock.now() > 0, map([1], fn(x: int) -> int return x + 1 end), or_else(Option.Some(3), 0), mine())
ARI
same "std imports" '[1] 1970 true [2] 3 mine' "$T/far/away/p.ari"
t 'there is no std/nope.ari' 'import "std/nope.ari"'
t 'too many parameters' "extern fn f($(seq -s ', ' -f 'a%g: int' 1 17))"
# full precision in JSON
t '[3.141592653589793,1234567890123456,0.1,0.30000000000000004,1e+300,-7] 0.1 2.0' 'import "std/json.ari" as json\nprint(json.stringify(json.parse("[3.141592653589793, 1234567890123456, 0.1, 0.30000000000000004, 1e300, -7]")), float_text(0.1), float_text(2))'
# runtime errors say who called
printf 'fn c()\n  let x = [1]\n  print(x[2])\nend\nfn b() c() end\nlet a = fn() b() end\na()\n' > "$T/trace.ari"
all_output trace "runtime error, $T/trace.ari:3: index out of range   called from $T/trace.ari:5   called from $T/trace.ari:6   called from $T/trace.ari:7" "$T/trace.ari"
t 'more calls' 'fn d(n: int) if n == 0 then error("deep") end d(n - 1) end\nd(100)'
printf 'fn bad() error("x") end\nfn ok() end\ntry bad() catch e end\nok()\nfn z() print([1][2]) end\nz()\n' > "$T/trace2.ari"
all_output "trace after catch" "runtime error, $T/trace2.ari:5: index out of range   called from $T/trace2.ari:6" "$T/trace2.ari"
# sorting with a comparison
cat > "$T/sort.ari" <<'ARI'
struct Bee
  name: string
  jars: int
end
fn more(a: Bee, b: Bee) -> bool return a.jars > b.jars end
var bees = [Bee("a", 2), Bee("b", 9), Bee("c", 2), Bee("d", 5)]
sort(bees, more)
var names = ""
for b in bees do names ..= b.name end
var xs = [3, 1, 2]
xs.sort(fn(a: int, b: int) -> bool return a > b end)
var flags = [true, false, true]
sort(flags, fn(a: bool, b: bool) -> bool return b and not a end)
var empty: [int] = []
sort(empty, fn(a: int, b: int) -> bool return a < b end)
var big: [string] = []
for i = 1, 500 do push(big, str(i * 7919 % 500)) end
sort(big, fn(a: string, b: string) -> bool
  let keep = [a .. "!", b .. "!"]
  return to_int(a) < to_int(b)
end)
print(names, xs, flags, big[1], big[2], big[500])
try sort(xs, fn(a: int, b: int) -> bool error("stop") return true end) catch e print(e, xs) end
try sort(xs, fn(a: int, b: int) -> bool push(xs, 1) return a < b end) catch e print(e) end
var seen = ""
fn look(a: int, b: int) -> bool
  check len(seen) > 0
  return a < b
end
for i = 1, 3 do
  seen ..= "s"
  sort(xs, look)
end
print(seen)
ARI
SORTED='bdac [3, 2, 1] [false, true, true] 0 1 499 stop [3, 2, 1] the list changed size while it was being sorted sss'
same sort "$SORTED" "$T/sort.ari"
export ARIS_GC_STRESS=1
same "sort while collecting" "$SORTED" "$T/sort.ari"
unset ARIS_GC_STRESS
t 'the comparison must be' 'var a = [1]\nsort(a, fn(x: int) -> bool return true end)'
# long strings used in turn must not be measured again each time
printf 'var a = "x"\nvar b = "y"\nfor i = 1, 19 do a ..= a end\nfor i = 1, 19 do b ..= b end\nvar n = 0\nfor i = 1, len(a) do if a[i] ~= b[i] then n += 1 end end\nprint(n)\n' > "$T/two.ari"
same "two long strings" 524288 "$T/two.ari"
# characters as opposed to bytes
t '5 6 é ["h", "é"] 3' 'import "std/utf8.ari" as utf8\nprint(utf8.length("héllo"), len("héllo"), utf8.sub("héllo", 2, 2), utf8.chars("hé"), utf8.length("a€🐝"))'
# callbacks that C does not keep
printf 'void each(long long n, void (*f)(void*,long long), void *d) { for (long long i = 1; i <= n; i++) f(d, i); }\n' > "$T/each.c"
cat > "$T/scoped.ari" <<'ARI'
extern "each.c" fn each(n: int, f: scoped fn(int))
var total = [0]
for i = 1, 300 do
  let s = "v" .. str(i)
  each(3, fn(x: int)
    let junk = s .. str(x)
    total[1] += x + len(s) - len(s)
  end)
end
print(total[1])
ARI
same "scoped callbacks" 1800 "$T/scoped.ari"
export ARIS_GC_STRESS=1
same "scoped callbacks while collecting" 1800 "$T/scoped.ari"
unset ARIS_GC_STRESS
# calling back from C, and lists passed to C
cat > "$T/cb.c" <<'C'
#include <string.h>
long long apply(long long (*f)(void*,long long), void *d, long long x) { return f(d, x); }
static long long (*saved)(void*,long long); static void *saved_d;
void store(long long (*f)(void*,long long), void *d) { saved = f; saved_d = d; }
long long fire(long long x) { return saved(saved_d, x); }
static long long finished;
void thrice(void (*f)(void*), void *d) { for (int i = 0; i < 3; i++) f(d); finished++; }
long long done(void) { return finished; }
void names(void (*f)(void*,const char*,double,_Bool), void *d) { char b[8]; strcpy(b, "bee"); f(d, b, 1.5, 1); strcpy(b, "gone"); }
void nulls(void (*f)(void*,const char*), void *d) { f(d, 0); }
void fill(long long *xs, long long n) { for (long long i = 0; i < n; i++) xs[i] = i * i; }
double total(const double *xs, long long n) { double s = 0; for (long long i = 0; i < n; i++) s += xs[i]; return s; }
long long letters(const char *const *xs, long long n) { long long s = 0; for (long long i = 0; i < n; i++) s += strlen(xs[i]); return s; }
long long after(const char *s, const long long *xs, long long n, void (*f)(void*), void *d) { f(d); long long t = strlen(s); for (long long i = 0; i < n; i++) t += xs[i]; return t; }
C
cat > "$T/cb.ari" <<'ARI'
extern "cb.c" fn apply(f: fn(int) -> int, x: int) -> int
extern "cb.c" fn store(f: fn(int) -> int)
extern "cb.c" fn fire(x: int) -> int
extern "cb.c" fn thrice(f: fn())
extern "cb.c" fn done() -> int
extern "cb.c" fn names(f: fn(string, float, bool))
extern "cb.c" fn nulls(f: fn(string))
extern "cb.c" fn fill(xs: [int])
extern "cb.c" fn total(xs: [float]) -> float
extern "cb.c" fn letters(xs: [string]) -> int
extern "cb.c" fn after(s: string, xs: [int], f: fn()) -> int
fn double(x: int) -> int return x * 2 end
fn junk()
  var xs: [string] = []
  for i = 1, 300 do push(xs, "j" .. str(i)) end
end
fn save(n: int)
  let word = "kept" .. str(n)
  store(fn(x: int) -> int
    print(word)
    return x
  end)
end
let k = 10
print(apply(double, 21), apply(fn(x: int) -> int return x + k end, 5))
save(7)
junk()
print(fire(8))
var hits = [0]
try thrice(fn() hits[1] += 1 error("inside") end) catch e print(e, hits[1], done()) end
try print(apply(fn(x: int) -> int return x // 0 end, 1)) catch e print(e) end
print(apply(fn(x: int) -> int
  try return apply(fn(y: int) -> int error("nested") return y end, x) catch e print(e) end
  return 5
end, 1))
names(fn(s: string, f: float, b: bool) junk() print(s, f, b) end)
try nulls(fn(s: string) end) catch e print(e) end
var xs = [0, 0, 0]
fill(xs)
let none: [string] = []
print(xs, total([1.5, 2.0]), letters(["ab", "cde"]), letters(none))
var grow = [1, 2, 3]
print(after("hi" .. "ve", grow, fn() for i = 1, 100 do push(grow, i) end junk() end))
fill([])
apply(fn(x: int) -> int
  error("not caught")
  return x
end, 1)
ARI
CB="42 15 kept7 8 inside 1 1 divide by zero nested 5 bee 1.5 true C passed no string to a callback [0, 1, 4] 3.5 5 0 10 runtime error, $T/cb.ari:46: not caught   called from $T/cb.ari:45"
for stress in "" 1; do
  got=$(ARIS_GC_STRESS=$stress; [ -n "$stress" ] && export ARIS_GC_STRESS; timeout 60 ./aris run "$T/cb.ari" 2>&1 | tr "\n" " ")
  if [ "$got" = "$CB " ]; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL callbacks (stress=$stress): $got"; fi
done
printf '#include <pthread.h>\nstatic void (*f)(void*); static void *d;\nstatic void *run(void *x) { f(d); return x; }\nvoid elsewhere(void (*g)(void*), void *e) { pthread_t t; f = g; d = e; pthread_create(&t, 0, run, 0); pthread_join(t, 0); }\n' > "$T/th.c"
t 'thread other than the main one' 'link "pthread"\nextern "th.c" fn elsewhere(f: fn())\nelsewhere(fn() print("no") end)'
t "callback's parameters" 'extern fn f(g: fn([int]))'
t 'a callback returns' 'extern fn f(g: fn() -> string)'
t 'lists can be passed to C' 'extern fn f(xs: [bool])'
t 'C functions return' 'extern fn f() -> [int]'
# graphics, checked against a stand-in for raylib (no window is opened)
${CC:-cc} -c -Istub stub/raylib.c -o "$T/r.o" && ar rcs "$T/libraylib.a" "$T/r.o"
export C_INCLUDE_PATH="$PWD/stub" LIBRARY_PATH="$T"
t 'frames 600' 'window(10, 10, "t")\nvar n = 0\nwhile running() do\nbegin_frame("black")\nrect(0, 0, 1, 1, "red")\nend_frame()\nn = n + 1\nend\nprint("frames", n)'
t 'call window() first' 'begin_frame("black")'
t 'unknown color' 'window(10, 10, "t")\nbegin_frame("mauve")'
t 'drawn' "window(9, 9, \"t\")\nbegin_frame(\"black\")\nsprite(\"$T/r.o\", 3, 32, 32, 1, 1, 90, 2)\nbegin_3d(0, 5, 5, 0, 0, 0)\ncube(0, 0, 0, 1, 1, 1, \"red\")\nsphere(0, 1, 0, 1, \"blue\")\ngrid(10, 1)\nend_3d()\nend_frame()\nprint(\"drawn\")"
t 'bad sprite frame' "window(9, 9, \"t\")\nsprite(\"$T/r.o\", 0, 99, 99, 1, 1, 0, 1)"
t 'shapes' 'window(9, 9, "t")\nbegin_frame("#102030")\nline(0, 0, 1, 1, rgb(1, 2, 3))\nbegin_3d(1, 1, 1, 0, 0, 0)\nline3d(0, 0, 0, 1, 1, 1, "red")\ncylinder(0, 0, 0, 0, 1, 2, "#ff000080")\nend_3d()\nprint("shapes", text_width("a", 10))\nend_frame()'
t 'color must look' 'window(9, 9, "t")\nbegin_frame("#12")'
t 'input ok' 'window(9, 9, "t")\nbegin_frame("black")\nif not mouse_right() and not mouse_clicked() and mouse_wheel() == 0 then print("input ok") end\ntext_font("stub/raylib.h", "a", 1, 1, 10, "red")\nend_frame()'
unset C_INCLUDE_PATH LIBRARY_PATH
rm -rf "$T"; echo "$pass passed, $fail failed"; [ $fail = 0 ]
