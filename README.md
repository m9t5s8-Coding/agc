# AGC

AGC is a statically typed, compiled systems language with a hand-written
parser, its own IR, and an LLVM backend. The compiler is written in C++20 and
uses `clang` to turn generated LLVM IR into executables.

> **Status:** This is an evolving compiler. Some syntax is only parsed or is
> currently a no-op. The current, honest status of every feature is in
> [`docs/README.md`](docs/README.md), and the working programs are in
> [`examples/`](examples/README.md).

## Requirements

- CMake 3.20 or newer
- A C++20 compiler
- `clang` available on `PATH`
- `nlohmann_json` installed as a CMake package

The compiler does **not** vendor `nlohmann/json` anymore. CMake resolves it with:

```cmake
find_package(nlohmann_json REQUIRED)
```

If the package lives outside the default search paths, configure with
`-DCMAKE_PREFIX_PATH=<prefix>`.

## Build

A convenience `Makefile` is provided. `CMakeLists.txt` is the source of truth
for flags, platform macros, install rules, and dependencies.

```sh
# Release is the default for single-config generators.
make release

# Other configurations.
make debug
make relwithdebinfo

# Or call CMake directly.
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
```

Platform selection is handled in CMake:

- Windows: `AGC_PLATFORM_WINDOWS=1`, plus `NOMINMAX` and
  `WIN32_LEAN_AND_MEAN`; the compiler uses `_spawnvp` to invoke `clang`.
- Linux and other Unix hosts: `AGC_PLATFORM_LINUX=1`; the compiler uses
  `fork` / `execvp` / `waitpid`.

## Run an example

```sh
build/agc examples/all_features.ag -I lib -o /tmp/ag_all_features
/tmp/ag_all_features

build/agc examples/guess_number.ag -I lib -o /tmp/ag_guess_number
/tmp/ag_guess_number
```

`-I lib` is only needed when running a compiler directly from the source tree
and the program uses `ag::...` modules. An installed compiler finds the standard
library automatically.

See [`examples/README.md`](examples/README.md) for the full example index.
Every runnable example is grouped as either a single `.ag` file or a folder when
it needs multiple files.

## Start a new project

Copy the starter template:

```sh
cp -r templates/agc-app ~/my-agc-app
cd ~/my-agc-app
make build
make run
```

It includes a `main.ag`, a local module under `modules/`, a Makefile, and
build/run/install targets. See [`templates/agc-app/README.md`](templates/agc-app/README.md).

## Install

Build as your normal user first, then install with elevated permissions only if
the prefix requires it:

```sh
make release
sudo cmake --install build

# Or install into a custom prefix without sudo.
make install PREFIX=$HOME/.local

# Convenience target: builds and installs under USER_PREFIX.
make user-install                  # defaults to ~/.local
make user-install USER_PREFIX=/opt/agc

agc --list-libraries
```

`make install` performs the install step only, so `sudo make install` will not
reconfigure or rebuild the tree as root.

### Installing an AGC-built application globally

Use `scripts/install-global.sh` to install an executable produced by `agc`:

```sh
# System-wide: /usr/local/bin/<name>
scripts/install-global.sh /path/to/app

# Current user only: ~/.local/bin/<name>
PREFIX=$HOME/.local scripts/install-global.sh /path/to/app

# Include data files beside the installed executable.
scripts/install-global.sh /path/to/app --assets /path/to/app/assets

# Remove it again.
scripts/install-global.sh --uninstall --name app
```

The script stores the real executable under `<prefix>/share/<name>/` and places
a small wrapper in `<prefix>/bin/<name>`. The wrapper exports `APP_HOME` and
`AGC_APP_HOME` so the application can find its own files. It uses `sudo`
automatically when the prefix is not writable by the current user.

The install tree contains:

```text
<prefix>/bin/agc
<prefix>/share/agc/modules/ag/agc.mod
<prefix>/share/agc/modules/ag/String.ag
<prefix>/share/agc/modules/ag/io.ag
<prefix>/share/agc/modules/ag/fs.ag
```

There is no `ag.ag` entry point. Load the part you need directly:

```ag
mod ag::String;
mod ag::io;

import ag::String { String, string_from };
import ag::io { println };

func main() -> int {
    var text: String = string_from("hello");
    text.append(", AGC");
    println(text);
    text.deallocate();
    return 0;
}
```

## Installed libraries

AGC packages are described by a line-based `agc.mod` manifest and installed
with the compiler:

```sh
agc --install ./my_library
agc --list-libraries

agc main.ag --lib-root ./my_modules -o app
AGC_PATH=./my_modules agc main.ag -o app
```

Package roots are searched in this order: the source file directory, `-I`,
`--lib-root`, `AGC_PATH`, the user root, the system root, then the current
directory. `--no-system-libs` disables `AGC_PATH` and the automatic user and
system roots.

Manifests can also add native linker arguments with `link-path` and `link`, and
`${PREFIX}` expands to the prefix the compiler was configured with. See
[`docs/18-library-system.md`](docs/18-library-system.md) and
[`examples/library_system/`](examples/library_system/README.md).

## Test

```sh
make test
```

This builds the compiler and smoke-tests representative working examples.

## Documentation

Start with [`docs/README.md`](docs/README.md). The chapters document only what
the current compiler actually does and mark each construct as **Runs**,
**Parse-only**, **No-op**, or **Missing**.

The original language design notes are preserved at
[`plans/design-notes.md`](plans/design-notes.md), and the syntax roadmap sketch
is at [`plans/plan.ag`](plans/plan.ag). Where either disagrees with the docs or
examples, the compiler wins.
