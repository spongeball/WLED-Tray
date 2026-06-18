# WLED Tray

A KDE Plasma 6 system tray controller for [WLED](https://kno.wled.ge/) light strips. Sits in your tray, lets you toggle power and adjust brightness without opening a browser. That's it.

![screenshot placeholder](docs/screenshot.png)

## What it does

- **mDNS discovery** — finds WLED devices on your LAN automatically via `_wled._tcp`. No IP hunting.
- **Power toggle** — left-click the popup or use the right-click menu.
- **Brightness** — slider in the popup, or just scroll the mouse wheel over the tray icon.
- **Tooltip** — hover the icon to see current brightness percentage at a glance.
- Fully native KDE style (Kirigami/Breeze). No Electron, no web view.

## Install

### Flatpak (easiest — works on any distro with KDE Plasma 6)

Download the latest `.flatpak` bundle from the [Releases page](../../releases/latest), then:

```bash
flatpak install wled-tray-v*.flatpak
flatpak run xyz.spongeball.wled-tray
```

To launch it automatically at login, add it to your autostart apps in System Settings → Autostart.

### Build from source

You'll need a KDE Plasma 6 system with the development packages for your distro.

**Fedora:**
```bash
sudo dnf install cmake extra-cmake-modules gcc-c++ \
  qt6-qtbase-devel qt6-qtdeclarative-devel \
  kf6-kirigami-devel kf6-kcoreaddons-devel \
  kf6-ki18n-devel kf6-kstatusnotifieritem-devel
```

**Arch:**
```bash
sudo pacman -S cmake extra-cmake-modules qt6-base qt6-declarative \
  kirigami kcoreaddons ki18n kstatusnotifieritem
```

**Ubuntu (KDE neon / 24.10+):**
```bash
sudo apt install cmake extra-cmake-modules \
  qt6-base-dev qt6-declarative-dev \
  libkf6kirigami-dev libkf6coreaddons-dev \
  libkf6i18n-dev libkf6statusnotifieritem-dev
```

Then build:
```bash
git clone https://github.com/spongeball/WLED-Tray
cd WLED-Tray
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/bin/wled-tray
```

## Usage

On first launch the app scans for WLED devices via mDNS. If your device is found it gets selected automatically. If not, type the IP address into the field in the popup.

The app respects `QT_QPA_PLATFORM` — if you set it yourself, that takes precedence.

## Requirements

- KDE Plasma 6 (Plasma 5 is not supported)
- A WLED device on the same LAN (any version with HTTP API support)
- mDNS discovery requires avahi or systemd-resolved with mDNS enabled on your network interface

## Contributing

Open an issue or pull request. The code is split into a backend library (`src/core/`) and a QML frontend (`src/qml/`).

The Flatpak manifest is in `flatpak/` if you want to improve the sandbox permissions.

## License

GPL-3.0-or-later
