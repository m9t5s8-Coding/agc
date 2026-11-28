# AGC examples

This directory contains the canonical examples for the current compiler.

- A single-file example is stored directly here as `name.ag`.
- An example that needs more than one file is stored in its own folder.
- Every command below is run from the repository root.
- From a source-tree build, add `-I lib` when an example uses `ag::...` modules.
  An installed compiler finds the standard library automatically.

Status labels are defined in [`docs/README.md`](../docs/README.md).

## Comprehensive tours

| Example | Status | What it shows |
| --- | --- | --- |
| [`all_features.ag`](all_features.ag) | **Runs** | One-file tour of implemented features: modules, functions, structs, enums, type-erased generics, sized integers, pointers, references, control flow, optional operators, `ag::String`, `ag::io`, and FFI. |
| [`demo.ag`](demo.ag) | **Runs** | Short structured demo of inline modules, structs, methods, enums, payload matching, and loops. Its exit code is intentionally the computed total, so do not treat a non-zero exit as a failure. |

```sh
build/agc examples/all_features.ag -I lib -o /tmp/ag_all_features
/tmp/ag_all_features

build/agc examples/demo.ag -o /tmp/ag_demo
/tmp/ag_demo
```

## Interactive examples

| Example | Status | What it shows |
| --- | --- | --- |
| [`guess_number.ag`](guess_number.ag) | **Runs** | Terminal input with `readln`, parsing with `string_to_int`, and a fixed reproducible secret. |
| [`io.ag`](io.ag) | **Runs** | `cout`, `cin`, `endl`, `flush`, `println`, `eprintln`, and `readln`. |

```sh
build/agc examples/guess_number.ag -I lib -o /tmp/ag_guess_number
/tmp/ag_guess_number

build/agc examples/io.ag -I lib -o /tmp/ag_io
printf 'AGC\n42\nnote\n' | /tmp/ag_io
```

## Focused single-file examples

| Example | Status | Feature |
| --- | --- | --- |
| [`constants.ag`](constants.ag) | **Runs** | `const`, literal bases, digit separators. |
| [`control_flow.ag`](control_flow.ag) | **Runs** | `loop`, `break`, `continue`, `while`, `for`. |
| [`extern_c.ag`](extern_c.ag) | **Runs** | `extern "c"`, scalar/pointer arguments, `void*` handles, cleanup. |
| [`for_loops.ag`](for_loops.ag) | **Runs** | Ranges, inclusive ranges, `by` steps, array iteration. |
| [`generics.ag`](generics.ag) | **Runs** | Type-erased generics, `guard`, and inference. |
| [`new_features.ag`](new_features.ag) | **Runs** | Named arguments, destructuring, pipelines, `??=`, `as`, `in`, and maps. |
| [`nullptr.ag`](nullptr.ag) | **Runs** | `null` / `nullptr` as a typed pointer literal. |
| [`optional_ops.ag`](optional_ops.ag) | **Runs** | `orelse`, `??`, and `orelse return`. |
| [`pointer_index.ag`](pointer_index.ag) | **Runs** | Scaled pointer indexing, pointer-to-pointer indexing, indexed lvalues. |
| [`references.ag`](references.ag) | **Runs** | `&T`, `&mut T`, raw pointers, `mut` parameters, by-value copies. |
| [`sized_ints.ag`](sized_ints.ag) | **Runs** | `u8`/`i8`/`u16`/`i16`/`u32`/`i32`/`u64`/`i64`, `bool`, `uint`, width rules. |
| [`static.ag`](static.ag) | **Runs** | Module and local `static`, `static func`, associated functions. |
| [`string_stl.ag`](string_stl.ag) | **Runs** | `ag::String` factories, operators, search/mutation helpers, cleanup. |
| [`tuples.ag`](tuples.ag) | **Runs** | Tuple literals and destructuring; indexing is still missing. |
| [`variadic.ag`](variadic.ag) | **Runs** | Variadic parameters and spread calls. |
| [`with_defer.ag`](with_defer.ag) | **Runs** | `with` scopes, normal-exit `defer`, explicit generic arguments. |

Most of these compile without `-I lib`; the ones that import `ag::io` or
`ag::String` need `-I lib` from the source tree:

```sh
build/agc examples/sized_ints.ag -o /tmp/ag_sized_ints
build/agc examples/references.ag -o /tmp/ag_references
build/agc examples/string_stl.ag -I lib -o /tmp/ag_string_stl
```

## Multi-file examples

| Example | Status | What it shows |
| --- | --- | --- |
| [`library_system/`](library_system/README.md) | **Runs** | Installing an `agc.mod` package and finding it through `--lib-root` or the user root. |
| [`self_host/`](self_host/README.md) | **Runs** | `main(argc, argv)`, whole-file I/O, dynamic buffers, and token output — the self-hosting foundation. |
| [`sfml/`](sfml/README.md) | **Runs** | Linking CSFML through a small C shim and opening an animated window. |
| [`string_module/`](string_module/) | **Runs** | A local two-file module: `main.ag` plus `String.ag`. |

```sh
build/agc examples/self_host/main.ag -I lib -o /tmp/ag_self_host
/tmp/ag_self_host examples/self_host/main.ag /tmp/tokens.txt

build/agc examples/string_module/main.ag -o /tmp/ag_string_module
/tmp/ag_string_module
```

## Not an example

The former `examples/plan.ag` and `examples/docx.txt` were design sketches, not
runnable programs. They now live at [`plans/plan.ag`](../plans/plan.ag) and
[`plans/design-notes.md`](../plans/design-notes.md). `plans/plan.ag` is
**Parse-only**: it checks that the parser accepts planned syntax, but it is not
semantically analysed and does not build.
