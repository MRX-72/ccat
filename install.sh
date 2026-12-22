#!/bin/sh
# Build and install ccat, its manual page, and shell completions.
set -eu

usage() {
    cat <<'EOF'
Usage: ./install.sh [OPTIONS]

Build ccat and install it as a Unix command.

Options:
  --prefix DIR    installation prefix (default: /usr/local as root,
                  $HOME/.local otherwise)
  --bindir DIR    binary directory (default: PREFIX/bin)
  --mandir DIR    man page directory (default: PREFIX/share/man/man1)
  --uninstall     remove installed files instead of installing
  -h, --help      show this help

Examples:
  ./install.sh                       install to ~/.local (no sudo needed)
  sudo ./install.sh                  install to /usr/local
  ./install.sh --prefix /opt/ccat    custom prefix
EOF
}

need_value() {
    if [ "$#" -lt 2 ]; then
        echo "install.sh: $1 requires a value" >&2
        exit 1
    fi
}

prefix=
bindir=
mandir=
uninstall=0

while [ "$#" -gt 0 ]; do
    case "$1" in
        --prefix)
            need_value "$@"
            prefix=$2
            shift 2
            ;;
        --prefix=*)
            prefix=${1#*=}
            shift
            ;;
        --bindir)
            need_value "$@"
            bindir=$2
            shift 2
            ;;
        --bindir=*)
            bindir=${1#*=}
            shift
            ;;
        --mandir)
            need_value "$@"
            mandir=$2
            shift 2
            ;;
        --mandir=*)
            mandir=${1#*=}
            shift
            ;;
        --uninstall)
            uninstall=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "install.sh: unknown option: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

if [ -z "$prefix" ]; then
    if [ "$(id -u)" -eq 0 ]; then
        prefix=/usr/local
    else
        prefix=$HOME/.local
    fi
fi
if [ -z "$bindir" ]; then
    bindir=$prefix/bin
fi
if [ -z "$mandir" ]; then
    mandir=$prefix/share/man/man1
fi
bashcompdir=$prefix/share/bash-completion/completions
zshcompdir=$prefix/share/zsh/site-functions

cd "$(dirname "$0")"

if [ "$uninstall" -eq 1 ]; then
    rm -f "$bindir/ccat" "$mandir/ccat.1" "$bashcompdir/ccat.bash" "$zshcompdir/_ccat"
    echo "ccat uninstalled from $prefix"
    exit 0
fi

if ! command -v make >/dev/null 2>&1; then
    echo "install.sh: make is required to build ccat" >&2
    exit 1
fi

make
if ! make install \
    PREFIX="$prefix" \
    BINDIR="$bindir" \
    MANDIR="$mandir" \
    BASHCOMPDIR="$bashcompdir" \
    ZSHCOMPDIR="$zshcompdir"; then
    echo >&2
    echo "install.sh: installation failed (permission denied?)." >&2
    echo "Try 'sudo ./install.sh' for a system-wide install, or" >&2
    echo "'./install.sh --prefix \"\$HOME/.local\"' for a user install." >&2
    exit 1
fi

echo
echo "ccat installed to $bindir/ccat"
echo "man page installed to $mandir/ccat.1"
case ":$PATH:" in
    *":$bindir:"*) ;;
    *)
        echo
        echo "Note: $bindir is not in your PATH."
        echo "Add it to your shell profile, for example:"
        echo "  export PATH=\"$bindir:\$PATH\""
        ;;
esac
