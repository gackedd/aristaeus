# Security

Aristaeus is young and has had no independent security audit. Don't use it to guard anything important.

## What a program can do
There is no sandbox. A program, including a package you import, can read and write any file you
can, run other programs and open connections. Only run code you trust.

## C code
`extern` runs native code with no checks at all. None of Aristaeus's bounds or overflow checks
apply inside it, and a package can ship its own C files. Read them as carefully as the rest.

## Web requests
`std/http.ari` allows only `http` and `https`, also after redirects, ignores `~/.curlrc`, and
sends POST data as it is. It does not block addresses on your own machine or network, so check
addresses that come from users.

## Packages
`aris.lock` records each package's address, tag, commit and a SHA-256 of its files, including
dependencies. Commit it. `aris install` refuses a package whose files have changed, and
`aris update` moves to the newest versions. A failed install or update leaves what you had.

The check happens at `aris install`, not at every build. It does not cover the package's `.git`
folder, and anyone who can edit your project can edit the lock too. The lock does not make a
package safe: read what you add.

## Other protections and limits
- Map hashing uses SipHash with a fresh random key each run.
- Programs started with `run` do not inherit your network connections.
- `random` is predictable. Use `secure_random` for tokens and codes.

## Networking
- `net_host(port)` accepts connections from this computer only.
- `net_host_public(port)` accepts them from any machine that can reach yours.
- No authentication and no encryption. Anyone who connects first becomes the peer.
  Treat every received message as untrusted, and never send secrets.
- A message over 64 KB drops the connection.

## Memory safety
Indexes are bounds-checked, integer arithmetic is overflow-checked and memory is managed by a
garbage collector. The collector is conservative and hand-written, so a bug there could corrupt
memory. The test suite, including tests that collect on every allocation, passes under
AddressSanitizer (with `detect_stack_use_after_return=0`, see [DEVELOPERS.md](DEVELOPERS.md)) and
UndefinedBehaviorSanitizer on Linux, and mutation runs of broken programs found no compiler crash. That lowers the risk; it does not prove there are no bugs.

## Limits
Recursion stops at 50,000 calls, though very large functions could exhaust the stack earlier.
Very long chains of operators in one expression are not limited. Memory use is not capped.

## Reporting
Open a private security advisory on GitHub (Security tab), not a public issue.
