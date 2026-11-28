# Installed AGC library example

This example installs the small `mymath` package outside the source tree and
then compiles a program that finds it automatically.

Layout:

```text
mymath/
  agc.mod
  mymath/
    vector.ag
main.ag
```

`mymath/agc.mod`:

```text
package mymath
version 1.0.0
namespace mymath
source-root .
module vector -> mymath/vector.ag
```

Install into a custom prefix and point the compiler at that prefix's module
root:

```sh
agc --install examples/library_system/mymath --prefix /tmp/agc-example-prefix
agc examples/library_system/main.ag \
    --lib-root /tmp/agc-example-prefix/share/agc/modules \
    -o /tmp/ag_library_system
/tmp/ag_library_system
echo $?    # 0
```

Or install into the user root and compile with no library flag at all:

```sh
agc --install examples/library_system/mymath
agc examples/library_system/main.ag -o /tmp/ag_library_system
```

`agc --list-libraries` shows discovered roots and installed package versions.
See [18 — Installed libraries](../../docs/18-library-system.md).
