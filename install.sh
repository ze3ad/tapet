#!/usr/bin/env bash
set -euo pipefail
PREFIX="${PREFIX:-/usr/local}"
cd "$(dirname "$0")"
meson setup build --prefix="$PREFIX" 2>/dev/null || meson setup build --prefix="$PREFIX" --wipe
ninja -C build
sudo ninja -C build install
mkdir -p "$HOME/wallpapers"
echo "Installed tapet. Wallpapers dir: $HOME/wallpapers"
