cmake_minimum_required(VERSION 3.20)

project(wled-tray
    VERSION 1.0.0
    DESCRIPTION "WLED System Tray Controller for KDE Plasma 6"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# ── Qt6 & KDE ECM ─────────────────────────────────────────────────────────────
find_package(ECM 6.0.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(FeatureSummary)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Network
    Qml
    Quick
    QuickControls2
)
# SVG support is loaded at runtime via Qt's image-format plugin (qt6-qtsvg).
# We don't need to link against Qt6::Svg at compile time for QIcon("*.svg").
find_package(Qt6 OPTIONAL_COMPONENTS Svg)

find_package(KF6 REQUIRED COMPONENTS
    CoreAddons
    I18n
    Kirigami
    StatusNotifierItem
)

# mDNS / Zeroconf — prefer QtNetworkAuth / system avahi via dbus
find_package(Qt6 QUIET COMPONENTS Network)

# ── Core library (libwledcore) ─────────────────────────────────────────────────
add_library(wledcore STATIC
    src/core/wledcontroller.cpp
    src/core/wledcontroller.h
    src/core/mdnsdiscovery.cpp
    src/core/mdnsdiscovery.h
)

target_include_directories(wledcore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
)

target_link_libraries(wledcore PUBLIC
    Qt6::Core
    Qt6::Network
    Qt6::Qml
    KF6::CoreAddons
)

# ── Standalone tray executable ─────────────────────────────────────────────────
add_executable(wled-tray
    src/main.cpp
    src/resources.qrc
)

target_link_libraries(wled-tray PRIVATE
    wledcore
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    KF6::CoreAddons
    KF6::I18n
    KF6::Kirigami
    KF6::StatusNotifierItem
)

install(TARGETS wled-tray DESTINATION ${KDE_INSTALL_BINDIR})

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
