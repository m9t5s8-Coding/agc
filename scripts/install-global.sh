#!/usr/bin/env bash
# Install an AGC-built application system-wide.
#
# The real executable is stored under <prefix>/share/<name>/ so that any files
# copied with --assets live beside it. A small wrapper is installed in
# <prefix>/bin/<name> and exports APP_HOME / AGC_APP_HOME for the application.

set -euo pipefail

PREFIX="${PREFIX:-/usr/local}"
NAME=""
NAME_SET=0
ASSETS=""
SOURCE=""
UNINSTALL=0

usage() {
  cat <<'EOF'
Usage:
  scripts/install-global.sh <executable> [options]
  scripts/install-global.sh --uninstall --name <name> [options]

Options:
  --prefix <dir>     Install prefix (default: /usr/local)
  --name <name>      Installed command name (default: executable basename)
  --assets <dir>     Copy this directory beside the installed executable
  --uninstall        Remove the installed command and application directory
  -h, --help         Show this help

Examples:
  sudo scripts/install-global.sh ~/agcat/agcat
  PREFIX=$HOME/.local scripts/install-global.sh ~/agcat/agcat
  scripts/install-global.sh ~/agcat/agcat --assets ~/agcat/assets
  scripts/install-global.sh --uninstall --name agcat
EOF
}

die() {
  printf 'Error: %s\n' "$*" >&2
  exit 1
}

writable_prefix() {
  local path="$1"
  while [[ ! -e "$path" && "$path" != "/" ]]; do
    path="$(dirname -- "$path")"
  done
  [[ -w "$path" ]]
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --prefix)
      [[ $# -ge 2 ]] || die "--prefix requires a directory"
      PREFIX="$2"
      shift 2
      ;;
    --name)
      [[ $# -ge 2 ]] || die "--name requires a name"
      NAME="$2"
      NAME_SET=1
      shift 2
      ;;
    --assets)
      [[ $# -ge 2 ]] || die "--assets requires a directory"
      ASSETS="$2"
      shift 2
      ;;
    --uninstall)
      UNINSTALL=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    -*)
      die "unknown option: $1"
      ;;
    *)
      [[ -z "$SOURCE" ]] || die "only one source path may be given"
      SOURCE="$1"
      shift
      ;;
  esac
done

if [[ -z "$NAME" ]]; then
  if [[ -n "$SOURCE" ]]; then
    NAME="$(basename -- "$SOURCE")"
    NAME="${NAME%.exe}"
  else
    die "--name is required with --uninstall"
  fi
fi

[[ -n "$NAME" ]] || die "empty application name"
[[ "$NAME" != */* ]] || die "--name must not contain a path separator"

BINDIR="$PREFIX/bin"
APP_DIR="$PREFIX/share/$NAME"

SUDO=()
if [[ $EUID -ne 0 ]] && ! writable_prefix "$PREFIX"; then
  command -v sudo >/dev/null 2>&1 || \
    die "'$PREFIX' is not writable and sudo was not found"
  SUDO=(sudo)
fi

if [[ $UNINSTALL -eq 1 ]]; then
  "${SUDO[@]}" rm -f -- "$BINDIR/$NAME"
  "${SUDO[@]}" rm -rf -- "$APP_DIR"
  printf 'Uninstalled %s\n' "$NAME"
  exit 0
fi

[[ -n "$SOURCE" ]] || die "an executable path is required"

# Allow passing an application directory instead of the executable file.
if [[ -d "$SOURCE" ]]; then
  candidate="$SOURCE/$NAME"
  if [[ ! -f "$candidate" ]]; then
    candidate="$(find "$SOURCE" -maxdepth 1 -type f -perm -u+x -print -quit)"
  fi
  [[ -n "$candidate" ]] || die "no executable found in '$SOURCE'"
  SOURCE="$candidate"
  if [[ $NAME_SET -eq 0 ]]; then
    NAME="$(basename -- "$SOURCE")"
    NAME="${NAME%.exe}"
  fi
  APP_DIR="$PREFIX/share/$NAME"
fi

[[ -f "$SOURCE" ]] || die "not a file: $SOURCE"

if [[ -n "$ASSETS" && ! -d "$ASSETS" ]]; then
  die "assets directory does not exist: $ASSETS"
fi

"${SUDO[@]}" install -d -- "$APP_DIR" "$BINDIR"
"${SUDO[@]}" install -Dm755 -- "$SOURCE" "$APP_DIR/$NAME"

if [[ -n "$ASSETS" ]]; then
  "${SUDO[@]}" cp -a -- "$ASSETS/." "$APP_DIR/"
fi

wrapper="$(mktemp)"
trap 'rm -f -- "$wrapper"' EXIT
printf -v app_dir_q '%q' "$APP_DIR"
printf -v app_exe_q '%q' "$APP_DIR/$NAME"
cat >"$wrapper" <<EOF
#!/bin/sh
# Installed by scripts/install-global.sh
APP_HOME=$app_dir_q
AGC_APP_HOME=$app_dir_q
export APP_HOME AGC_APP_HOME
exec $app_exe_q "\$@"
EOF

"${SUDO[@]}" install -Dm755 -- "$wrapper" "$BINDIR/$NAME"

printf 'Installed %s\n' "$NAME"
printf '  command: %s\n' "$BINDIR/$NAME"
printf '  files:   %s\n' "$APP_DIR"
if [[ -n "$ASSETS" ]]; then
  printf '  assets:  copied from %s\n' "$ASSETS"
fi
printf 'Run: %s\n' "$NAME"
