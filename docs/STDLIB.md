# Standard library

## Built in
| Area | Functions |
|---|---|
| Output, input | `print` `read_line` `input_ready` |
| Convert | `str` `to_int` `to_float` `parse_int(s, fallback)` `parse_float(s, fallback)` `ord` `chr` |
| Text | `len` `split` `join` `trim` `upper` `lower` `find` `replace` `substring` `starts_with` `ends_with` `contains` |
| Lists | `len` `push` `pop` `insert` `remove_at` `slice` `contains` `sort` `reverse` |
| Maps | `len` `has` `get(m, key, fallback)` `remove` `keys` |
| Math | `abs` `min` `max` `clamp` `lerp` `sqrt` `pow` `sin` `cos` `atan2` `floor` `ceil` `round` `random(lo, hi)` |
| Files | `read_file` `write_file` `append_file` `file_exists` `list_dir` `read_bytes` `write_bytes` |
| System | `args` `env` `exit` `run(program, args)` `clock_seconds` `wait` |
| Errors | `error` `check` |
| Tasks | `spawn` `await` |
| C pointers | `is_null` `null_ptr` |

`random` is predictable; use `secure_random(lo, hi)` for passwords, codes and tokens.
`run` and `read_file` stop with an error on binary data; use `run_bytes` and `read_bytes`.

## Libraries
Import from the `lib` folder.

| File | Has |
|---|---|
| `list.ari` | `map` `filter` `reduce` `index_of` |
| `option.ari` | `or_else` `is_some` |
| `json.ari` | `parse` `stringify` |
| `http.ari` | `get` `post`, including https (needs `curl`) |
| `sqlite.ari` | `open` `query` `close` (needs `libsqlite3-dev`) |
| `time.ari` | `now` `format` `date_utc` `parse_utc` |
| `tcp.ari` | `listen` `accept` `connect` `receive` `send_line` `close`, many connections |

```lua
import "../lib/json.ari" as json

match json.parse("{\"jars\": 3}")
case json.Value.Object(fields) then print(json.stringify(fields["jars"]))
case json.Value.Null, json.Value.Bool, json.Value.Num, json.Value.Text, json.Value.List then print("not an object")
end
```
