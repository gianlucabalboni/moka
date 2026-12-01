#!/usr/bin/env sh
set -eu

REPO="gianlucabalboni/moka"
OS="$(uname -s)"
ARCH="$(uname -m)"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

case "$OS" in
    Linux)
        PKG="moka-linux-x86_64"
        ARCHIVE="$PKG.tar.gz"
        URL="https://github.com/$REPO/releases/latest/download/$ARCHIVE"
        echo "Downloading $URL..."
        curl -fsSL "$URL" -o "$TMP_DIR/$ARCHIVE"
        tar -xzf "$TMP_DIR/$ARCHIVE" -C "$TMP_DIR"
        ;;
    Darwin)
        PKG="moka-macos-$ARCH"
        ARCHIVE="$PKG.zip"
        URL="https://github.com/$REPO/releases/latest/download/$ARCHIVE"
        echo "Downloading $URL..."
        curl -fsSL "$URL" -o "$TMP_DIR/$ARCHIVE"
        unzip -q "$TMP_DIR/$ARCHIVE" -d "$TMP_DIR"
        ;;
    *)
        echo "Unsupported OS: $OS" >&2
        exit 1
        ;;
esac

sh "$TMP_DIR/$PKG/install.sh"
