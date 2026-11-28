# AGC implementation notes

Working notes for the compiler, not a user-facing specification. Current status
labels are defined in [`../docs/README.md`](../docs/README.md). For examples of
working syntax, use [`../examples/README.md`](../examples/README.md).

## Implemented

### Data declarations and built-ins

- Struct memory layout, member variables and assignment, struct literals,
  `impl` methods, user-defined type validation, and `pub` / `priv` visibility.
- Enums with payloads, `match` expressions, expression-bodied functions, unnamed
  parameters, and trailing default arguments.
- Module-level and local `const` declarations require an initializer. Integer
  literals accept `0x`, `0b`, `0o`, and `_` separators.
- The `agc:` built-in namespace provides `agc:write`, `agc:read`, `agc:exit`,
  `agc:alloc`, `agc:free`, `agc:memcpy`, and `agc:strcpy`; the copy helpers use
  8-byte chunks. `read`, `write`, and `exit` are ordinary call expressions now.

### Pointers, references, and indexing

- `char*` behaves as a C-style byte pointer. It interoperates with `string` and
  string literals, supports byte indexing and char literals, and `let` bindings
  reject writes through the pointer.
- Pass-by-value, pass-by-reference (`&T` / `&mut T`), and pass-by-pointer (`T*`)
  are supported. `&value` / `&mut value` create references; references are
  transparent for reads and assignments, while raw pointers still require `*`.
- Reference parameters accept either explicit `f(&value)` or implicit `f(value)`
  for lvalue arguments. Aggregates passed by value are copied, shared
  references reject writes, and pointer arithmetic scales by the pointee size.
- Function parameters are immutable by default. `mut name: Type` allows
  rebinding the parameter and mutating by-value struct fields; writes through
  pointers and references follow their own type rules.
- Indexing works for every pointer/reference type: `values[2]` scales,
  `matrix[0][1]` walks pointer-to-pointer indices, aggregate pointees stay
  addresses, and `char*` / `string` keep byte-sized loads and stores.
- Indexed lvalues support assignment, compound assignment, `++` / `--`,
  address-of, and implicit address passing to pointer parameters.
- `examples/references.ag`, `examples/pointer_index.ag`, and
  `examples/constants.ag` cover these features.

### Modules and standard library

- `import` makes a module's public functions, operators, and type names visible.
- Module files resolve next to the declaring source file and through `-I` /
  `--lib-root` search paths. A module file is loaded only once even when several
  importers name it.
- File parts work as expected: `mod ag::String;` loads `ag/String.ag` into the
  `ag` namespace, so the public type is `ag::String`. Other parts such as
  `ag/Vector.ag` are not parsed unless requested.
- `lib/ag/String.ag` provides a `std::string`-style `ag::String` with owned
  buffers, concatenation, search, slicing, comparison, integer conversion, and
  stream-style operators.
- `static` works for module-level values (`static var`, `static let`,
  `static const`) and local variables. Local statics use a hidden module-level
  slot; literal initializers are placed in the data section and non-literal
  initializers run exactly once through a hidden guard.
- `static func` inside `impl` declares an associated function with no receiver,
  callable as `Type::method(...)`. Methods without `self` are treated as
  associated automatically. `examples/static.ag` covers these forms.
- Module-level `var` / `let` / `const` names are stored under their qualified
  module path, so imports can bring them into scope and part spellings such as
  `ag::io::cout` resolve correctly.
- `lib/ag/io.ag` provides iostream-style `cout` / `cin`, overloaded `<<` and
  `>>` (including implicit `&mut` operator parameters for `cin >> value`),
  `endl`, `flush`, `println`, `eprintln`, and `readln`. `agc:write_err` writes
  to stderr. `examples/io.ag` demonstrates stream output and integer input.

### Control flow and functions

- `for` supports integer ranges (`0..n`, `0..=n`, optional `by step`) and
  iteration over sized pointers and arrays with `for value in values` or
  `for index, value in values`. `continue` jumps to a dedicated update label so
  the loop variable still advances.
- `loop { ... }`, `break`, and `continue` work for unlabeled loops, including
  nested loops.
- Variadic parameters (`func sum(values: int...)`) receive a count slot followed
  by packed arguments. Call sites can pass values directly or spread an array
  with `...values`; `for value in values` recovers the count from the slot.
- Attributes such as `@inline` and `@deprecated("...")` are parsed and ignored.
- `value orelse fallback` and `value ?? fallback` treat zero as absent;
  `value orelse return expr` returns from the enclosing function.
- `examples/for_loops.ag`, `examples/variadic.ag`,
  `examples/control_flow.ag`, and `examples/optional_ops.ag` cover these forms.

### Generics, inference, and parsed syntax

- Generic syntax is parsed and type-erased: `struct Stack<T>`, `impl<T>
  Stack<T>`, `func max<T>(...) -> T where T: Ord`, `<T, const N: int>`, generic
  arguments such as `Result<int, string>`, and `T[]` / `T[N]` / `T?` suffixes.
- Generic parameters are opaque pointer-sized types and are compatible with
  concrete types. There is no monomorphization or specialization yet.
- `let name = value;` and `var name = value;` infer from the initializer.
- Array literals produce a heap-allocated pointer to the element type; empty
  literals are `void*`.
- `guard (condition) else { ... }` runs the else body on a false condition, and
  ternary `condition ? then : else` works as an expression.
- `examples/generics.ag` exercises generic structs/functions, array literals,
  `guard`, and inference.

### Backend and build system

- LLVM is the default executable backend. `-o` builds with LLVM; the native
  NASM CLI (`-asm` and legacy `-o text`) has been removed for now.
- CMake defaults single-config generators to `Release`, resolves
  `nlohmann_json` with `find_package(...)`, and selects platform macros for
  Windows and Linux.

## Partial or no-op

- `with (let x = value) { ... }` introduces scoped bindings. Block-local
  `defer` statements run in reverse order at normal block exit; cleanup still
  does not run on early `return` / `break`. `examples/with_defer.ag` covers this.
- Explicit generic call arguments (`max<int>(a, b)`) are erased before overload
  resolution.
- Tuple types, tuple literals, and `let (a, b) = pair;` destructuring use
  pointer-sized slots with element types tracked for the bindings. Struct
  destructuring (`let Point { x, y } = p;`) is implemented too. Named or indexed
  tuple access is not. `examples/tuples.ag` covers tuples.
- Anonymous functions and function types (`func(int) -> int`) are parsed as
  opaque callable values, but lambdas do not execute: first-class calls and
  closure environments are missing.
- `async` / `await`, `unsafe { ... }`, and `test "name" { ... }` are parsed as
  markers. Test bodies are compiled out and not analysed.
- Postfix `?` / `!` are accepted as no-ops. Real `Result` / `Option` runtime
  types are still missing.
- Float literals, `type` aliases, `extern "c"` declarations, `comptime`
  markers, `trait` declarations, and `impl Trait for Type` are accepted, but
  float arithmetic, trait dispatch, and compile-time evaluation remain partial.

## Next

- `plans/plan.ag` parses completely with
  `build/agc plans/plan.ag -I lib --parse-only`.
- F-strings, raw and triple-quoted strings, `until`, `loop` expressions,
  labelled loops, `if let` / `while let`, struct destructuring, `box`,
  pipelines (`|>`), `as` casts, `in` membership, `??=`, map literals with
  `for (key, value)`, named arguments, channel send/receive (`<-`), and
  `spawn { ... }` are parsed or lowered. `examples/new_features.ag` covers the
  runnable subset only.
- Still missing: real `Result` / `Option`, optional chaining (`?.`),
  `sizeof<T>`, content comparison for string literals with `==`, first-class
  function values and closures, generic monomorphization, and the
  `ag::math` / `ag::mem` / `ag::sync` libraries referenced by `plans/plan.ag`.
  A limited `ag::fs` module exists; its planned breadth is not complete.
- Enforce `pub` on struct, enum, and module declarations.
- Add explicit pointee const qualifiers and pointer subtraction.

## Long term

Build all features with a clean structure: LLVM IR first, then revisit a native
IR backend if it is still useful.
