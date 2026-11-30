# AGC app starter

A small, self-contained project for starting a new AGC application.

```text
.
├── main.ag
├── modules/
│   └── greeter.ag
├── Makefile
└── README.md
```

## Quick start

Copy this folder and build it:

```sh
cp -r templates/agc-app ~/my-agc-app
cd ~/my-agc-app

make build
make run
```

Expected output:

```text
Hello from AGC
```

Pass an argument:

```sh
./app hello
```

Expected output:

```text
hello
```

## Requirements

- `agc` installed and on `PATH`, or a compiler built from this repository.

If you are still inside the AGC source tree and want to use the fresh build,
point the Makefile at it:

```sh
make AGC=../../build/agc INCLUDES="-I ../../lib -I modules" build
```

`-I ../../lib` finds `ag::io` from the source tree. An installed compiler finds
the standard library automatically, so plain `make build` is enough.

## Source layout

- `main.ag` — program entry point.
- `modules/greeter.ag` — a local module loaded by `mod greeter;`.

`greeter.ag` is found because `Makefile` passes `-I modules`. If you add more
single-file modules, put them in `modules/` and load them the same way.

For a package with an `agc.mod` manifest, put it in its own folder and install
it with:

```sh
agc --install ./my_package
agc main.ag -o app
```

See [`../../docs/18-library-system.md`](../../docs/18-library-system.md) for
installed-library details.

## Make targets

```sh
make build         # compile main.ag
make run           # build and run ./app
make install       # install to /usr/local/bin/app
make user-install  # install to ~/.local/bin/app
make uninstall     # remove /usr/local/bin/app
make clean         # remove ./app
```

Override the installed command name with `NAME`:

```sh
make install NAME=mytool
```

For a user install, make sure `~/.local/bin` is on `PATH`.
