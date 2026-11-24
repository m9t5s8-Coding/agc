# Self-hosting foundation example

This program is written in AGC and reads another AGC source file, tokenizes it,
and writes a token report. It demonstrates the host capabilities needed before
a compiler can be written in AGC itself:

- `main(argc, argv)` for input paths
- `ag::fs::read_file` / `write_text` for whole-file I/O
- growable `int*` arrays for tokens
- `ag::String` for building text output
- `agc:alloc` / `agc:free` / `agc:memcpy` for manual dynamic storage

Build and run from the repository root:

```sh
build/agc examples/self_host/main.ag -I lib -o /tmp/ag_self_host
/tmp/ag_self_host examples/self_host/main.ag /tmp/tokens.txt
```

The first argument is the source to scan; the optional second argument is the
report file. Without a first argument the example scans its own source file.
Without a second argument the report is printed to stdout only.

See [`docs/17-self-hosting.md`](../../docs/17-self-hosting.md) for the full
bootstrap roadmap and the remaining limitations to design around.
