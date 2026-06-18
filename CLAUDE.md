# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build & Run

```bash
# Configure + build (output in ./build/)
./build.sh

# Run directly after building
./build/bin/wled-tray

# Install system-wide (requires sudo)
./build.sh --install

# Install the Plasmoid locally (no root needed) and test it
./build.sh --install-plasmoid
plasmoidviewer -a org.kde.wled-tray
```

Manual CMake (if you need a Debug build):
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
```

There are no automated tests.

## Architecture

The app is split into a C++ backend library and a QML frontend. The backend is compiled as a static lib (`wledcore`) and linked into the `wled-tray` executable.

### Backend (`src/core/`)

- **`WledController`** — the single QObject exposed to QML as the `wledController` context property. Owns all HTTP communication via `QNetworkAccessManager`. Uses WLED's simple HTTP API (`/win&T=1`, `/win&A=128`, etc.). All state changes are optimistic (update local state, revert on network error). Properties: `isOn`, `brightness`, `targetIp`, `devices` (QVariantList of maps), `busy`, `statusMessage`.
- **`MdnsDiscovery`** — sends a raw mDNS PTR query over UDP multicast (224.0.0.251:5353) for `_wled._tcp.local`. Does not use avahi/QDnsLookup deliberately (system resolvers don't handle mDNS PTR). Emits `deviceDiscovered(WledDevice)` per response and `discoveryFinished()` after a 3-second timeout.

### Frontend (`src/qml/`)

- **`main.qml`** — `Kirigami.ApplicationWindow` configured as a frameless, always-on-top tool window (no taskbar entry). Hides on focus loss. Popup positioning is handled in C++ (`positionNearTray` in `main.cpp`) relative to the KDE panel edge.
- **`MainPage.qml`** — `Kirigami.Page` with the full control UI. Binds directly to `wledController` context property. Slider sends `setBrightness` only on release to avoid flooding the device.

### Tray integration (`src/main.cpp`)

`KStatusNotifierItem` provides the system tray icon via D-Bus SNI protocol. Key behaviors wired here:
- **Left-click** (`activateRequested`) → toggle popup visibility, reposition near tray
- **Scroll wheel** (`scrollRequested`) → `controller.setBrightness(brightness ± step)`, where step = `delta * 10`
- **Tooltip** → live-updated with current on/off state and brightness %

QML files are bundled as Qt resources (`src/resources.qrc`). Adding a new QML file requires registering it in `resources.qrc`.

### Plasmoid (`plasmoid/`)

A separate KDE Plasmoid package that reuses `MainPage.qml` (copied or symlinked). Not built by CMake — installed directly as a directory under `~/.local/share/plasma/plasmoids/`.

## Key conventions

- The app forces `QT_QPA_PLATFORM=xcb` at startup (unless already set) so `QWindow::setPosition()` is honoured. Native Wayland compositors ignore top-level position requests.
- `QT_QUICK_CONTROLS_STYLE` is forced to `org.kde.desktop` for Breeze styling.
- Brightness is stored as 0–255 internally (WLED native range) and converted to % only for display.
- The scroll step (currently `delta * 10` brightness units per notch) is hardcoded in `main.cpp:157`.
