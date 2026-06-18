#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QIcon>
#include <QWindow>
#include <QQuickWindow>

#include <KLocalizedString>
#include <KAboutData>

#include "wledcontroller.h"

int main(int argc, char *argv[])
{
    // QApplication required for QSystemTrayIcon
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false); // keep alive when window is hidden

    // Must be called before any i18n() use so KLocalizedString knows the catalog.
    KLocalizedString::setApplicationDomain("wled-tray");

    KAboutData aboutData(
        QStringLiteral("wled-tray"),
        i18n("WLED Tray"),
        QStringLiteral("1.0.0"),
        i18n("System tray controller for WLED light strips"),
        KAboutLicense::GPL_V3
    );
    KAboutData::setApplicationData(aboutData);
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("light-on"), QIcon::fromTheme(QStringLiteral("preferences-desktop-color"))));

    // ── Backend ───────────────────────────────────────────────────────────────
    WledController controller;

    // ── QML Engine ────────────────────────────────────────────────────────────
    QQmlApplicationEngine engine;

    // Register the WledDevice struct so QML can read device list maps
    qRegisterMetaType<WledDevice>("WledDevice");

    // Expose the controller as a singleton context property
    engine.rootContext()->setContextProperty(QStringLiteral("wledController"), &controller);

    // Kirigami style: use org.kde.desktop (Breeze) on the desktop
    qputenv("QT_QUICK_CONTROLS_STYLE", "org.kde.desktop");

    const QUrl mainQml(QStringLiteral("qrc:/qml/main.qml"));
    engine.load(mainQml);

    if (engine.rootObjects().isEmpty()) {
        qCritical("Failed to load QML root");
        return 1;
    }

    // ── System Tray ───────────────────────────────────────────────────────────
    QSystemTrayIcon tray;
    tray.setIcon(app.windowIcon());
    tray.setToolTip(i18n("WLED Controller"));

    // Find the root QQuickWindow to show/hide on tray click
    QQuickWindow *rootWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());

    auto toggleWindow = [rootWindow]() {
        if (!rootWindow) return;
        if (rootWindow->isVisible()) {
            rootWindow->hide();
        } else {
            rootWindow->show();
            rootWindow->raise();
            rootWindow->requestActivate();
        }
    };

    // Left-click toggles the popup window
    QObject::connect(&tray, &QSystemTrayIcon::activated,
                     [toggleWindow](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            toggleWindow();
    });

    // Right-click context menu
    QMenu *menu = new QMenu();
    QAction *showAction = menu->addAction(i18n("Show / Hide"));
    QObject::connect(showAction, &QAction::triggered, toggleWindow);

    QAction *discoverAction = menu->addAction(i18n("Scan for Devices"));
    QObject::connect(discoverAction, &QAction::triggered, &controller, &WledController::discoverDevices);

    menu->addSeparator();

    QAction *toggleAction = menu->addAction(i18n("Toggle Power"));
    QObject::connect(toggleAction, &QAction::triggered, &controller, &WledController::togglePower);

    menu->addSeparator();

    QAction *quitAction = menu->addAction(i18n("Quit"));
    QObject::connect(quitAction, &QAction::triggered, &app, &QApplication::quit);

    tray.setContextMenu(menu);
    tray.show();

    // Kick off initial device discovery
    controller.discoverDevices();

    return app.exec();
}
