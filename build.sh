#!/usr/bin/env bash
# Quick build helper — wraps CMake configure + build.
# Usage: ./build.sh [--install]
set -euo pipefail

BUILD_DIR="${BUILD_DIR:-build}"

cmake -B "$BUILD_DIR" \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_INSTALL_PREFIX=/usr

cmake --build "$BUILD_DIR" --parallel "$(nproc)"

if [[ "${1:-}" == "--install" ]]; then
    sudo cmake --install "$BUILD_DIR"
    echo "Installed. Run: wled-tray"
fi

# Install the Plasmoid locally without root
PLASMOID_DIR="$HOME/.local/share/plasma/plasmoids/org.kde.wled-tray"
if [[ "${1:-}" == "--install-plasmoid" || "${2:-}" == "--install-plasmoid" ]]; then
    mkdir -p "$PLASMOID_DIR"
    cp -r plasmoid/. "$PLASMOID_DIR/"
    echo "Plasmoid installed to $PLASMOID_DIR"
    echo "Run: plasmoidviewer -a org.kde.wled-tray   (to test)"
fi
