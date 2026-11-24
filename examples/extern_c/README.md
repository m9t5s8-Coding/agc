# `extern "c"` example

This example calls C functions directly from AGC. It demonstrates the patterns
that work with the current FFI:

- scalar arguments and returns: `strlen`, `strcmp`, `puts`
- opaque handles as `void*`: `fopen` / `fclose`
- `u64` for C `size_t` counts: `fread` / `fwrite`
- `null` checks for failed `fopen`
- cleanup with `agc:free` and `remove`

All symbols used here are in the C runtime, so clang links them automatically:

```sh
build/agc examples/extern_c/main.ag -o /tmp/ag_extern_demo
/tmp/ag_extern_demo
```

Pass a path as the first argument to choose a different temporary file:

```sh
/tmp/ag_extern_demo /tmp/agc_extern_demo.txt
```

## Calling other C libraries

AGC uses the exact C symbol name. You still have to write the declaration
yourself; AGC does not read C headers. For libraries outside the C runtime,
provide the library at link time:

```sh
build/agc app.ag -L /path/to/lib -l mylib -o app
build/agc app.ag --link-arg /path/to/libmylib.a -o app
```

On Windows, pass the import `.lib` with `--link-arg`; the matching `.dll` must be
next to the executable or on `PATH`. Runtime `LoadLibrary` / `dlopen` is not
supported, so the library must be chosen when the program is linked.

## Current FFI limits

Not directly callable through `extern "c"`:

- C varargs such as `printf` / `sprintf` — use `puts`, `write`, or build a string.
- Structs passed by value — use pointers or write a small C shim.
- Callbacks / function pointers — e.g. `qsort` needs a shim or another design.
- `double` as a source FFI type — use `float` or a C shim.

See [`docs/05-functions.md`](../../docs/05-functions.md) for the full type table.
For ready-made file I/O, use [`lib/ag/fs.ag`](../../lib/ag/fs.ag) instead:

```ag
mod ag::fs;
import ag::fs { read_file, write_text, file_exists, run };
```
