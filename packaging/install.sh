#!/bin/sh
set -eu

VERSION="0.4.2"
REPOSITORY="segfaultcafe/flecha"
INSTALL_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/flecha"
BIN_DIR="${XDG_BIN_HOME:-$HOME/.local/bin}"
ARCHIVE=""
CHECKSUM_FILE=""

usage() {
    cat <<'EOF'
Install the Flecha compiler, Longbow, and flecha-lsp from a GitHub release.

Usage: install.sh [options]
  --version X.Y.Z       Release to install (default: 0.4.2)
  --install-root PATH   Versioned installation root
  --bin-dir PATH        Directory for command symlinks
  --archive PATH        Install a local release archive
  --checksums PATH      SHA256SUMS for a local archive
  -h, --help            Show this help
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --version) VERSION=${2:?missing version}; shift 2 ;;
        --install-root) INSTALL_ROOT=${2:?missing install root}; shift 2 ;;
        --bin-dir) BIN_DIR=${2:?missing bin directory}; shift 2 ;;
        --archive) ARCHIVE=${2:?missing archive}; shift 2 ;;
        --checksums) CHECKSUM_FILE=${2:?missing checksum file}; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

case "$VERSION" in
    *[!0-9.]*|.*|*..*|*.) echo "Invalid release version: $VERSION" >&2; exit 2 ;;
esac

system=$(uname -s)
machine=$(uname -m)
case "$system:$machine" in
    Linux:x86_64|Linux:amd64) platform=linux-x86_64 ;;
    Darwin:x86_64) platform=macos-x86_64 ;;
    Darwin:arm64|Darwin:aarch64) platform=macos-arm64 ;;
    *) echo "Flecha does not publish a bundle for $system/$machine yet." >&2; exit 1 ;;
esac

asset="flecha-$VERSION-$platform.tar.gz"
temporary_directory=$(mktemp -d "${TMPDIR:-/tmp}/flecha-install.XXXXXX")
cleanup() { rm -rf "$temporary_directory"; }
trap cleanup EXIT HUP INT TERM

if [ -n "$ARCHIVE" ]; then
    archive_path=$ARCHIVE
else
    command -v curl >/dev/null 2>&1 || {
        echo "curl is required to install Flecha." >&2
        exit 1
    }
    archive_path="$temporary_directory/$asset"
    release_url="https://github.com/$REPOSITORY/releases/download/v$VERSION"
    echo "Downloading Flecha $VERSION for $platform..."
    curl --fail --location --proto '=https' --tlsv1.2 \
        --output "$archive_path" "$release_url/$asset"
    CHECKSUM_FILE="$temporary_directory/SHA256SUMS"
    curl --fail --location --proto '=https' --tlsv1.2 \
        --output "$CHECKSUM_FILE" "$release_url/SHA256SUMS"
fi

if [ -n "$CHECKSUM_FILE" ]; then
    expected=$(awk -v asset="$asset" '$2 == asset || $2 == "*" asset { print $1 }' \
        "$CHECKSUM_FILE")
    if [ -z "$expected" ]; then
        echo "No checksum for $asset in $CHECKSUM_FILE" >&2
        exit 1
    fi
    if command -v sha256sum >/dev/null 2>&1; then
        actual=$(sha256sum "$archive_path" | awk '{print $1}')
    elif command -v shasum >/dev/null 2>&1; then
        actual=$(shasum -a 256 "$archive_path" | awk '{print $1}')
    else
        echo "sha256sum or shasum is required to verify Flecha." >&2
        exit 1
    fi
    if [ "$actual" != "$expected" ]; then
        echo "Checksum verification failed for $asset" >&2
        exit 1
    fi
fi

unpacked="$temporary_directory/unpacked"
mkdir -p "$unpacked"
tar -xzf "$archive_path" -C "$unpacked"
bundle="$unpacked/flecha-$VERSION-$platform"
for tool in flecha longbow flecha-lsp; do
    if [ ! -x "$bundle/bin/$tool" ]; then
        echo "Release archive is missing bin/$tool" >&2
        exit 1
    fi
done

version_root="$INSTALL_ROOT/versions/$VERSION"
if [ -e "$version_root" ]; then
    echo "Flecha $VERSION is already installed at $version_root" >&2
    exit 1
fi
mkdir -p "$INSTALL_ROOT/versions" "$BIN_DIR"
mv "$bundle" "$version_root"
ln -sfn "$version_root" "$INSTALL_ROOT/current"
for tool in flecha longbow flecha-lsp; do
    ln -sfn "$INSTALL_ROOT/current/bin/$tool" "$BIN_DIR/$tool"
done

echo "Installed Flecha $VERSION, Longbow, and flecha-lsp in $version_root"
case ":${PATH:-}:" in
    *:"$BIN_DIR":*) ;;
    *) echo "Add $BIN_DIR to PATH, then restart your shell." ;;
esac
