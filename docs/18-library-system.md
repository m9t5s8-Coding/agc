# 18 — Installed libraries

This chapter describes the system-level library layout. It is about finding AGC
source files and native link flags; it does not add new language syntax.

> **Runs.** Installed source libraries, manifests, automatic linker flags,
> install/list tooling, and versioned package directories are implemented.

---

## 18.1 The short version

A library author writes:

```text
mymath/
  agc.mod
  mymath/
    vector.ag
```

`mymath/agc.mod`:

```text
package mymath
version 1.0.0
namespace mymath
source-root .
module vector -> mymath/vector.ag
```

`mymath/mymath/vector.ag`:

```ag
pub func dot(a: int, b: int) -> int => a * b;
```

Install it:

```sh
agc --install ./mymath
```

Then any program can use it without `-I`:

```ag
mod mymath::vector;
import mymath::vector { dot };

func main() -> int {
    return dot(6, 7) - 42;
}
```

```sh
agc main.ag -o app
```

`mod` still does the file lookup. `import` still only creates name aliases. A
runnable version of this example is in
[`examples/library_system/`](../examples/library_system/README.md).

---

## 18.2 What CMake installs

After:

```sh
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build -j2
sudo cmake --install build
```

the installed tree contains:

```text
/usr/local/bin/agc
/usr/local/share/agc/modules/ag/agc.mod
/usr/local/share/agc/modules/ag/io.ag
/usr/local/share/agc/modules/ag/String.ag
/usr/local/share/agc/modules/ag/fs.ag
```

There is no installed `ag.ag` entry point. Load individual parts with
`mod ag::String;`, `mod ag::io;`, or `mod ag::fs;`.

The system root is fixed when `agc` is configured with
`-DCMAKE_INSTALL_PREFIX=...`. A later `cmake --install --prefix ...` relocates
the files but does not change the compiled-in root; use `AGC_PATH` or
`--lib-root` for relocated trees.

The compiler is built with that module root compiled in, so this works from any
directory:

```ag
mod ag::io;
import ag::io { println };

func main() -> int {
    println("hello");
    return 0;
}
```

```sh
agc hello.ag -o hello
```

When working directly in the source tree, `-I lib` still works exactly as
before:

```sh
build/agc hello.ag -I lib -o hello
```

---

## 18.3 Search order

For `mod a::b;`, the compiler maps the module path to `a/b.ag` and searches
these roots in order:

1. the directory of the file containing the `mod` statement;
2. each `-I <dir>` root, in command-line order;
3. each `--lib-root <dir>` root, in command-line order;
4. each `AGC_PATH` directory;
5. the user library root;
6. the system library root compiled into `agc`;
7. the current working directory as a fallback.

Inside a root, an installed package directory is checked before the plain
`<root>/<path>.ag` file. That is what lets a manifest control module paths and
link flags.

`AGC_PATH` uses `:` on Linux and `;` on Windows.

The user library root is:

| Platform | Default |
| --- | --- |
| Linux with `XDG_DATA_HOME` set | `$XDG_DATA_HOME/agc/modules` |
| Linux otherwise | `$HOME/.local/share/agc/modules` |
| Windows with `LOCALAPPDATA` set | `%LOCALAPPDATA%\agc\modules` |
| Windows otherwise | `%USERPROFILE%\AppData\Local\agc\modules` |

The system root is normally `<prefix>/share/agc/modules`.

Pass `--no-system-libs` to disable steps 4–6. Local source directories,
`-I`, and `--lib-root` still work:

```sh
agc main.ag --no-system-libs -I ./ag -o app
```

> **Runs.** All search roots above are implemented. There is no source-level
> `-D` or conditional compilation.

---

## 18.4 The `agc.mod` manifest

A package is a directory containing an `agc.mod` file. The format is line based;
`#` starts a comment. Each recognised line is `key value`.

```text
# mymath/agc.mod
package mymath
version 1.0.0
namespace mymath
source-root .
module vector -> mymath/vector.ag
```

| Field | Meaning |
| --- | --- |
| `package` | Package directory name. Required for `--install`. |
| `version` | Version shown by `--list-libraries` and used when sorting versioned directories. |
| `namespace` | Informational namespace shown by `--list-libraries`. Module lookup still comes from the `mod` path. |
| `source-root` | Directory inside the package that contains `.ag` files. `.` means the package directory itself. |
| `module name -> path` | Override the file used for one module. `name` is the module path without `.ag`. |
| `link-path <dir>` | Add `-L<dir>` to clang when a module from the package is loaded. |
| `link <arg>` | Add one raw linker argument, such as `-lm` or an archive path. |

`module` keys may be written as `vector` or `vector.ag`. Unrecognised lines are
ignored.

`${PREFIX}` is expanded in `source-root`, `module`, `link-path`, and `link`. It
means the CMake install prefix compiled into `agc`, not the directory passed to
a later `--install` command.

Example with native link metadata:

```text
package native
version 1.0.0
namespace native
source-root native

link-path ${PREFIX}/lib/agc
link -lmynative
```

The link arguments are added only when a module from that package is actually
loaded. Command-line `-L`, `-l`, and `--link-arg` values are kept, and duplicate
manifest arguments are removed.

> **Runs.** This manifest format is implemented. There is no TOML/JSON parser,
> shell expansion, or arbitrary command execution in manifests.

---

## 18.5 Install and list commands

Install into the user library root:

```sh
agc --install ./mymath
```

Install into a custom prefix instead:

```sh
agc --install ./mymath --prefix /tmp/agc-prefix
agc main.ag --lib-root /tmp/agc-prefix/share/agc/modules -o app
```

A custom prefix is not searched automatically; pass `--lib-root` or set
`AGC_PATH` to its `share/agc/modules` directory.

List discovered packages:

```sh
agc --list-libraries
AGC_PATH=/path/to/modules agc --list-libraries
```

Output includes every active root, then each package with its manifest version
and namespace.

`--install` replaces an existing active `root/<package>` directory with the
source directory. It does not install native libraries; place those yourself
under the path referenced by `link-path`.

> **Runs.** `--install`, `--prefix`, and `--list-libraries` are implemented.

---

## 18.6 Versioned packages

Two layouts are supported:

```text
modules/
  mymath/                 # active package, always tried first
    agc.mod
    ...
  mymath-1.0.0/           # fallback
    agc.mod
    ...
  mymath-2.0.0/
    agc.mod
    ...
```

Selection rules:

1. `root/<package>/` wins if it exists.
2. Otherwise `root/<package>-<version>/` directories with a matching
   `package` field in `agc.mod` are tried, highest numeric version first.
3. Source code never names a version; it still says `mod mymath::vector;`.

`agc --install` always installs the active, unversioned layout. Versioned
directories are useful for manual installs or CMake package rules.

> **Runs.** Active-first and highest-version fallback are implemented.
> **Missing.** Source-level version requests and a lock file are not implemented.

---

## 18.7 Native FFI with a library package

An installed package can hide its `extern "c"` declarations behind an AGC
module:

```text
native/
  agc.mod
  native/
    magic.ag
```

`native/native/magic.ag`:

```ag
extern "c" {
    func agc_magic() -> int;
}

pub func magic() -> int => agc_magic();
```

`native/agc.mod`:

```text
package native
version 1.0.0
namespace native
source-root native

link-path /path/to/native/lib
link -lmagic
```

Use it like any other module:

```ag
mod native::magic;
import native::magic { magic };

func main() -> int {
    return magic() - 42;
}
```

No `-L` or `-l` is needed on the command line; the manifest supplies them.

> **Runs.** Manifest link flags are passed to clang. Link-time FFI is supported
> on Linux and Windows as described in [05 — Functions](05-functions.md).
> **Missing.** Runtime `LoadLibrary`/`dlopen`, Windows `.dll` imports without an
> import library, callbacks, C varargs, and by-value struct FFI.

---

## 18.8 What is not in this system

- **Missing.** Separate AGC compilation units, object files, or archives.
  Every loaded module is parsed into the same compiler invocation.
- **Missing.** Package dependency declarations or automatic dependency install.
- **Missing.** Source-level version selection, e.g. `mod mymath@2::vector;`.
- **Missing.** A compiler cache keyed by package version.
- **Missing.** A source-level `#ifdef`-style conditional compilation system.

See also [17 — Building toward a self-hosted compiler](17-self-hosting.md).
