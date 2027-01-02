# Roadmap to 1.0

Done recently: callbacks from C, passing lists to C, built-in `std/` libraries, HTTP status codes,
strict JSON, sorting with a comparison, call traces.

Needed before 1.0:
- Windows without WSL
- A faster, precise memory manager for large long-running programs
- Encrypted servers (TLS) built on an established library
- A sandbox or permission story for packages
- Testing on macOS
- Regular expressions and other standard library gaps
- Deeper documentation
- Threads that share memory
- Verification with real raylib (graphics have only been tested against a stand-in), then lights
  and shadows
- A frozen language: after 1.0, updates should not break existing programs
