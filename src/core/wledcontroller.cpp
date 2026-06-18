#include "wledcontroller.h"
#include "mdnsdiscovery.h"

#include <QNetworkRequest>
#include <QUrl>
#include <QVariantMap>

WledController::WledController(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
    , m_discovery(new MdnsDiscovery(this))
{
    connect(m_discovery, &MdnsDiscovery::deviceDiscovered,
            this,        &WledController::onDeviceDiscovered);
    connect(m_discovery, &MdnsDiscovery::discoveryFinished,
            this,        &WledController::onDiscoveryFinished);
}

WledController::~WledController() = default;

// ── Public API ────────────────────────────────────────────────────────────────

void WledController::togglePower()
{
    setPower(!m_isOn);
}

void WledController::setPower(bool on)
{
    if (m_targetIp.isEmpty()) {
        setStatus(QStringLiteral("No device selected"));
        return;
    }
    // WLED HTTP API: /win&T=1 (on) / /win&T=0 (off)
    sendGet(on ? QStringLiteral("/win&T=1") : QStringLiteral("/win&T=0"));
    // Optimistically update state; revert on error via requestError signal.
    m_isOn = on;
    Q_EMIT isOnChanged();
}

void WledController::setBrightness(int value)
{
    value = qBound(0, value, 255);
    if (m_targetIp.isEmpty()) {
        setStatus(QStringLiteral("No device selected"));
        return;
    }
    // WLED HTTP API: /win&A=[0-255]
    sendGet(QStringLiteral("/win&A=%1").arg(value));
    m_brightness = value;
    Q_EMIT brightnessChanged();
}

void WledController::setTargetIp(const QString &ip)
{
    if (m_targetIp == ip) return;
    m_targetIp = ip;
    Q_EMIT targetIpChanged();
}

void WledController::setScrollStep(int value)
{
    value = qBound(1, value, 50);
    if (m_scrollStep == value) return;
    m_scrollStep = value;
    Q_EMIT scrollStepChanged();
}

void WledController::discoverDevices()
{
    m_devices.clear();
    Q_EMIT devicesChanged();
    setStatus(QStringLiteral("Scanning for WLED devices…"));
    m_discovery->startDiscovery();
}

// ── Private helpers ───────────────────────────────────────────────────────────

QString WledController::baseUrl() const
{
    // Support "host:port" as well as plain "host"
    if (m_targetIp.contains(QLatin1Char(':')))
        return QStringLiteral("http://") + m_targetIp;
    return QStringLiteral("http://") + m_targetIp;
}

void WledController::sendGet(const QString &path)
{
    if (m_busy) return; // drop duplicate in-flight requests
    setBusy(true);

    const QUrl url(baseUrl() + path);
    QNetworkRequest request(url);
    request.setTransferTimeout(4000); // 4-second timeout

    QNetworkReply *reply = m_nam->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        setBusy(false);
        if (reply->error() != QNetworkReply::NoError) {
            const QString errMsg = reply->errorString();
            setStatus(QStringLiteral("Error: ") + errMsg);
            Q_EMIT requestError(errMsg);
            // Revert optimistic power state on failure
            m_isOn = !m_isOn;
            Q_EMIT isOnChanged();
        } else {
            setStatus(QStringLiteral("OK"));
        }
        reply->deleteLater();
    });
}

void WledController::setBusy(bool b)
{
    if (m_busy == b) return;
    m_busy = b;
    Q_EMIT busyChanged();
}

void WledController::setStatus(const QString &msg)
{
    if (m_statusMessage == msg) return;
    m_statusMessage = msg;
    Q_EMIT statusMessageChanged();
}

// ── mDNS slots ────────────────────────────────────────────────────────────────

void WledController::onDeviceDiscovered(const WledDevice &device)
{
    // Avoid duplicates by address
    for (const auto &d : std::as_const(m_devices)) {
        if (d.address == device.address) return;
    }
    m_devices.append(device);
    Q_EMIT devicesChanged();

    // Auto-select the first found device if none selected yet
    if (m_targetIp.isEmpty()) {
        setTargetIp(device.address);
    }
}

void WledController::onDiscoveryFinished()
{
    if (m_devices.isEmpty())
        setStatus(QStringLiteral("No WLED devices found on local network"));
    else
        setStatus(QStringLiteral("Found %1 device(s)").arg(m_devices.size()));
}

QVariantList WledController::devicesVariant() const
{
    QVariantList result;
    result.reserve(m_devices.size());
    for (const auto &d : std::as_const(m_devices)) {
        QVariantMap map;
        map[QStringLiteral("name")]    = d.name;
        map[QStringLiteral("address")] = d.address;
        map[QStringLiteral("port")]    = d.port;
        result.append(map);
    }
    return result;
}
