<p align="center">
  <img src="assets/logo.png" alt="Aristaeus" width="600">
</p>


A small, typed, general-purpose language with Luau-style syntax that compiles to native code through C.
Named for the Greek god of beekeeping.

```lua
struct Bee
  name: string
  jars: int
end

let bees = [Bee("Clover", 4), Bee("Thyme", 9)]
var total = 0
for bee in bees do total += bee.jars end
print(`{len(bees)} hives made {total} jars`)
```

## Features
- Static types with local inference, checked before the program runs
- Structs, lists, maps, string interpolation, `x.f()` call style
- try/catch, enums with exhaustive match, generic functions, function values
- A git-based package manager (`aris add`) and VS Code highlighting
- Calls C libraries with `extern`; SQLite, dates and TCP libraries included
- Parallel tasks
- Imports, files, command line arguments, two-player networking
- Garbage collection
- Optional 2D graphics, sound and basic 3D through [raylib](https://www.raylib.com)
- `--json` errors for editors and AI tools

## Quick start
Needs gcc or clang on Linux, macOS or Windows (WSL).

```sh
sh build.sh
./aris run examples/demo.ari
sh tests.sh
```

`sudo make install` puts `aris` on your PATH.

## Docs
- [Language reference](docs/LANGUAGE.md)
- [Graphics, sound and networking](docs/GRAPHICS.md)
- [Compiler internals](docs/DEVELOPERS.md)
- [Contributing](CONTRIBUTING.md)

## Editor
Copy `editor/vscode` to `~/.vscode/extensions/aristaeus` and restart VS Code.

## Status
Version 0.13, early and changing. Graphics have only been tested against a stand-in for raylib.

## License
MIT
