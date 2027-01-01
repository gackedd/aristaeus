# Getting started

## Install
You need gcc or clang. On Ubuntu or Windows (inside WSL): `sudo apt install build-essential`.
On macOS: `xcode-select --install`.

```sh
git clone https://github.com/gackedd/aristaeus
cd aristaeus
sh build.sh
sudo make install     # optional: puts aris on your PATH
```

## First program
Save as `hello.ari` and run `aris run hello.ari` (or `./aris run hello.ari`).

```lua
print("What's your name?")
let name = read_line()
print(`Hello, {name}!`)
```

## Commands
| Command | Does |
|---|---|
| `aris run file.ari [args]` | compile and run |
| `aris build file.ari -o app` | make a standalone program |
| `aris check file.ari [--json]` | report errors without running |
| `aris new name` | start a project |
| `aris add name git-url [tag]` / `aris install` / `aris update` | packages |
| `aris version` | show the version |

## A small app: word counter
```lua
let words = args()
if len(words) == 0 or not file_exists(words[1]) then
  print("usage: wordcount FILE")
  exit(1)
end

var counts: {string: int} = {}
for line in split(read_file(words[1]), "\n") do
  for word in split(lower(trim(line)), " ") do
    if word ~= "" then counts[word] = get(counts, word, 0) + 1 end
  end
end
for word, n in counts do print(`{word}: {n}`) end
```
