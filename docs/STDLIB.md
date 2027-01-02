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
They are built into `aris`, so `import "std/NAME.ari"` works from any folder. The source is in
`lib/`.

| Import | Has |
|---|---|
| `std/list.ari` | `map` `filter` `reduce` `index_of` |
| `std/option.ari` | `or_else` `is_some` |
| `std/json.ari` | `parse` `stringify` |
| `std/http.ari` | `get` `post`, including https (needs `curl`) |
| `std/sqlite.ari` | `open` `query` `close` (needs `libsqlite3-dev`) |
| `std/time.ari` | `now` `format` `format_utc` `date_utc` `parse_utc` |
| `std/tcp.ari` | `listen` `listen_public` `accept` `connect` `receive` `send_line` `close` |

### JSON
`parse` is strict and raises an error on anything that is not valid JSON. Two limits: `\u0000`
is rejected because strings can't hold a zero byte, and raw bytes in text are not checked for
valid UTF-8. All numbers are floats, so very large integers lose precision.

```lua
import "std/json.ari" as json

match json.parse("{\"jars\": 3}")
case json.Value.Object(fields) then print(json.stringify(fields["jars"]))
case json.Value.Null, json.Value.Bool, json.Value.Num, json.Value.Text, json.Value.List then print("not an object")
end
```

### HTTP
`get(url)` and `post(url, content_type, data)` return the HTTP status and the body.
A 404 or 500 is a normal return. A request that gets no answer raises an error. Only `http` and
`https` are allowed, redirects are followed, and a request gives up after 30 seconds. The body
must be text.

```lua
import "std/http.ari" as http

try
  let status, body = http.get("https://example.com")
  if status == 200 then print(body) else print("server said", status) end
catch e
  print(e)
end
```
