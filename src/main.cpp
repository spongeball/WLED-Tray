#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QMenu>
#include <QAction>
#include <QIcon>
#include <QPixmap>
#include <QScreen>
#include <QTimer>
#include <QQuickWindow>

#include <KLocalizedString>
#include <KAboutData>
#include <KStatusNotifierItem>

#include "wledcontroller.h"

// ── Popup positioning ─────────────────────────────────────────────────────────
//
// `anchor` is the position reported by KStatusNotifierItem::activateRequested —
// the cursor coordinates supplied by the KDE panel via the SNI D-Bus protocol.
// These come from the Wayland-native panel process, so they are always correct
// (no XWayland cold-pointer problem).
//
static void positionNearTray(QQuickWindow *win, const QPoint &anchor)
{
    QScreen *screen = QGuiApplication::screenAt(anchor);
    if (!screen) screen = QGuiApplication::primaryScreen();

    const QRect full  = screen->geometry();
    const QRect avail = screen->availableGeometry();
    const int w   = win->width()  > 1 ? win->width()  : 352;
    const int h   = win->height() > 1 ? win->height() : 352;
    const int gap = 4;

    int x, y;

    if (avail.top() > full.top()) {
        // Panel at top → open downward
        y = avail.top() + gap;
        x = anchor.x() - w / 2;
    } else if (avail.bottom() < full.bottom()) {
        // Panel at bottom → open upward
        y = avail.bottom() - h - gap;
        x = anchor.x() - w / 2;
    } else if (avail.left() > full.left()) {
        // Panel at left → open rightward
        x = avail.left() + gap;
        y = anchor.y() - h / 2;
    } else {
        // Panel at right
        x = avail.right() - w - gap;
        y = anchor.y() - h / 2;
    }

    x = qBound(avail.left(), x, avail.right()  - w);
    y = qBound(avail.top(),  y, avail.bottom() - h);

    win->setPosition(x, y);
}

static void showPopup(QQuickWindow *win, const QPoint &anchor)
{
    positionNearTray(win, anchor);
    win->show();
    win->raise();
    win->requestActivate();
    // Re-apply one event-loop tick later in case KWin overrides the position
    QTimer::singleShot(0, win, [win, anchor]() { positionNearTray(win, anchor); });
}

int main(int argc, char *argv[])
{
    // XCB ensures QWindow::setPosition() is honoured.
    // On native Wayland the compositor ignores position requests for top-levels.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "xcb");

    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);

    KLocalizedString::setApplicationDomain("wled-tray");

    // Load our custom SVG icon from QRC; Qt6::Svg makes this available.
    const QIcon appIcon(QStringLiteral(":/icons/wled-tray.svg"));

    KAboutData about(QStringLiteral("wled-tray"), i18n("WLED Tray"),
                     QStringLiteral("1.0.0"),
                     i18n("System tray controller for WLED light strips"),
                     KAboutLicense::GPL_V3,
                     {}, {},
                     QStringLiteral("https://github.com/spongeball/WLED-Tray"));
    about.addAuthor(i18n("spongeball"), {}, QStringLiteral("mail@spongeball.xyz"));
    KAboutData::setApplicationData(about);
    app.setWindowIcon(appIcon);

    // ── Backend ───────────────────────────────────────────────────────────────
    WledController controller;

    // ── QML engine ───────────────────────────────────────────────────────────
    QQmlApplicationEngine engine;
    qRegisterMetaType<WledDevice>("WledDevice");
    engine.rootContext()->setContextProperty(QStringLiteral("wledController"), &controller);
    qputenv("QT_QUICK_CONTROLS_STYLE", "org.kde.desktop");

    engine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));
    if (engine.rootObjects().isEmpty()) {
        qCritical("Failed to load QML root");
        return 1;
    }
    QQuickWindow *rootWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());

    // ── KStatusNotifierItem ───────────────────────────────────────────────────
    // KStatusNotifierItem speaks SNI D-Bus natively, giving us:
    //   • scrollRequested(int delta, Qt::Orientation) — wheel over the icon
    //   • activateRequested(bool, QPoint)             — left-click with real coords
    //   • Rich tooltip: icon + title + subtitle
    KStatusNotifierItem tray(QStringLiteral("wled-tray"), &app);
    tray.setTitle(i18n("WLED Controller"));
    tray.setStatus(KStatusNotifierItem::Active); // always visible in the tray
    tray.setIconByPixmap(appIcon);               // use our bundled SVG icon

    // ── Tooltip: "WLED Controller / Brightness: 75%" ─────────────────────────
    // Tooltip: icon from theme (best shown in KDE's tooltip bubble),
    // title fixed, subtitle live-updated with brightness %.
    auto updateTooltip = [&tray, &controller]() {
        const QString tooltipIcon = controller.isOn()
            ? QStringLiteral("light-on")
            : QStringLiteral("light-off");

        const QString sub = controller.isOn()
            ? i18n("Brightness: %1%",
                   qRound(controller.brightness() * 100.0 / 255.0))
            : i18n("Off");

        tray.setToolTip(tooltipIcon, i18n("WLED Controller"), sub);
        // Tray icon stays as our custom SVG — no setIconByName/Pixmap here
        // so the custom icon is never overwritten by state changes.
    };
    QObject::connect(&controller, &WledController::isOnChanged,     updateTooltip);
    QObject::connect(&controller, &WledController::brightnessChanged, updateTooltip);
    updateTooltip();

    // ── Left-click: toggle popup ──────────────────────────────────────────────
    QObject::connect(&tray, &KStatusNotifierItem::activateRequested,
                     [rootWindow](bool /*active*/, const QPoint &pos) {
        if (!rootWindow) return;
        if (rootWindow->isVisible())
            rootWindow->hide();
        else
            showPopup(rootWindow, pos);
    });

    // ── Mouse wheel: adjust brightness ────────────────────────────────────────
    // delta from the SNI Scroll() D-Bus call is in "steps" (1 per notch).
    QObject::connect(&tray, &KStatusNotifierItem::scrollRequested,
                     [&controller](int delta, Qt::Orientation orient) {
        if (orient != Qt::Vertical || !controller.isOn()) return;
        const int step = (delta > 0 ? 1 : -1) * controller.scrollStep();
        controller.setBrightness(qBound(0, controller.brightness() + step, 255));
    });

    // ── Context menu (right-click) ────────────────────────────────────────────
    auto *menu = new QMenu();

    QObject::connect(menu->addAction(i18n("Show / Hide")), &QAction::triggered,
                     [rootWindow, &tray]() {
        if (!rootWindow) return;
        if (rootWindow->isVisible()) {
            rootWindow->hide();
        } else {
            // Re-use last known cursor position as anchor fallback
            showPopup(rootWindow, QCursor::pos());
        }
    });

    QObject::connect(menu->addAction(i18n("Scan for Devices")), &QAction::triggered,
                     &controller, &WledController::discoverDevices);
    menu->addSeparator();
    QObject::connect(menu->addAction(i18n("Toggle Power")), &QAction::triggered,
                     &controller, &WledController::togglePower);
    menu->addSeparator();
    QObject::connect(menu->addAction(i18n("Quit")), &QAction::triggered,
                     &app, &QApplication::quit);

    tray.setContextMenu(menu);

    controller.discoverDevices();
    return app.exec();
}
