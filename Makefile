# Convenience wrapper around CMake.  CMakeLists.txt is the source of truth for
# compiler flags, platform macros, install rules, and dependencies.

CMAKE ?= cmake
JOBS ?= 2
BUILD_DIR ?= build
PREFIX ?=
USER_PREFIX ?= $(HOME)/.local

ifeq ($(OS),Windows_NT)
  PLATFORM := windows
  AGC := $(BUILD_DIR)/agc.exe
else
  PLATFORM := $(shell uname -s | tr '[:upper:]' '[:lower:]')
  AGC := $(BUILD_DIR)/agc
endif

INSTALL_ARGS := $(if $(PREFIX),--prefix $(PREFIX),)

.PHONY: all release debug relwithdebinfo install user-install test list-libraries clean help

all: release

release:
	$(CMAKE) -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release
	$(CMAKE) --build $(BUILD_DIR) -j $(JOBS)

debug:
	$(CMAKE) -S . -B $(BUILD_DIR)-debug -DCMAKE_BUILD_TYPE=Debug
	$(CMAKE) --build $(BUILD_DIR)-debug -j $(JOBS)

relwithdebinfo:
	$(CMAKE) -S . -B $(BUILD_DIR)-relwithdebinfo -DCMAKE_BUILD_TYPE=RelWithDebInfo
	$(CMAKE) --build $(BUILD_DIR)-relwithdebinfo -j $(JOBS)

# Install only; build separately so `sudo make install` never runs CMake as root.
install:
	@if [ ! -x "$(AGC)" ]; then \
	  echo "Run 'make release' before 'make install'." >&2; \
	  exit 1; \
	fi
	$(CMAKE) --install $(BUILD_DIR) $(INSTALL_ARGS)

user-install: release
	$(CMAKE) --install $(BUILD_DIR) --prefix "$(USER_PREFIX)"

test: release
	$(AGC) examples/all_features.ag -I lib -o $(BUILD_DIR)/all_features_test
	$(BUILD_DIR)/all_features_test
	$(AGC) examples/sized_ints.ag -o $(BUILD_DIR)/sized_ints_test
	$(BUILD_DIR)/sized_ints_test
	$(AGC) examples/guess_number.ag -I lib --parse-only
	$(AGC) plans/plan.ag -I lib --parse-only

list-libraries: release
	$(AGC) --list-libraries

clean:
	$(CMAKE) -E remove_directory $(BUILD_DIR)
	$(CMAKE) -E remove_directory $(BUILD_DIR)-debug
	$(CMAKE) -E remove_directory $(BUILD_DIR)-relwithdebinfo

help:
	@echo "AGC build targets ($(PLATFORM)):"
	@echo "  release          Configure and build with CMAKE_BUILD_TYPE=Release"
	@echo "  debug            Build in $(BUILD_DIR)-debug"
	@echo "  relwithdebinfo   Build in $(BUILD_DIR)-relwithdebinfo"
	@echo "  install          Install a built tree (run 'make release' first; PREFIX=... supported)"
	@echo "  user-install     Build and install under USER_PREFIX (default: ~/local)"
	@echo "  test             Build and smoke-test representative examples"
	@echo "  list-libraries   Show library roots and installed packages"
	@echo "  clean            Remove all CMake build directories"
