# AGC project wrapper. The compiler is the source of truth for language syntax;
# this file only makes build/run/install convenient.

AGC ?= agc
SRC ?= main.ag
BIN ?= app
NAME ?= $(BIN)
INCLUDES ?= -I modules

.PHONY: all build run clean install user-install uninstall help

all: build

build:
	$(AGC) $(SRC) $(INCLUDES) -o $(BIN)

run: build
	./$(BIN)

clean:
	rm -f -- $(BIN)

install: build
	sudo install -Dm755 -- $(BIN) /usr/local/bin/$(NAME)

user-install: build
	install -Dm755 -- $(BIN) $(HOME)/.local/bin/$(NAME)

uninstall:
	sudo rm -f -- /usr/local/bin/$(NAME)

help:
	@echo "AGC project targets:"
	@echo "  build         Compile $(SRC) to $(BIN)"
	@echo "  run           Build and run $(BIN)"
	@echo "  install       Build and install to /usr/local/bin/$(NAME)"
	@echo "  user-install  Build and install to ~/.local/bin/$(NAME)"
	@echo "  uninstall     Remove /usr/local/bin/$(NAME)"
	@echo "  clean         Remove $(BIN)"
