#!/usr/bin/env sh
set -eu

PREFIX="${PREFIX:-$HOME/.local}"
MOKA_SHARE="$PREFIX/share/moka"

rm -rf "$PREFIX/bin/mokac" "$MOKA_SHARE"
echo "Uninstalled mokac from $PREFIX/bin/mokac and $MOKA_SHARE"
