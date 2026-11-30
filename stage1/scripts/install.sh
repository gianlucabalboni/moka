#!/usr/bin/env sh
set -eu

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
PREFIX="${PREFIX:-$HOME/.local}"
MOKA_SHARE="$PREFIX/share/moka"

if [ ! -f "$SCRIPT_DIR/mokac" ] || [ ! -d "$SCRIPT_DIR/std" ] || [ ! -d "$SCRIPT_DIR/runtime" ]; then
    echo "error: run install.sh from the extracted Moka release directory" >&2
    exit 1
fi

mkdir -p "$PREFIX/bin" "$MOKA_SHARE"
cp "$SCRIPT_DIR/mokac" "$MOKA_SHARE/mokac"
chmod +x "$MOKA_SHARE/mokac"
rm -rf "$MOKA_SHARE/std" "$MOKA_SHARE/runtime"
cp -r "$SCRIPT_DIR/std" "$MOKA_SHARE/std"
cp -r "$SCRIPT_DIR/runtime" "$MOKA_SHARE/runtime"

printf '#!/usr/bin/env sh\nexec "%s/mokac" --std-dir "%s/std" --runtime-dir "%s/runtime" "$@"\n' \
    "$MOKA_SHARE" "$MOKA_SHARE" "$MOKA_SHARE" > "$PREFIX/bin/mokac"
chmod +x "$PREFIX/bin/mokac"

echo "Installed mokac globally to $PREFIX/bin/mokac"
case ":$PATH:" in
    *":$PREFIX/bin:"*) ;;
    *)
        echo "Note: add '$PREFIX/bin' to your PATH (e.g. export PATH=\"$PREFIX/bin:\$PATH\")"
        ;;
esac
