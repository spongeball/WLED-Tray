#pragma once

#include <QObject>
#include <QString>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QList>

// Lightweight value type representing a discovered WLED device.
struct WledDevice {
    QString name;    // mDNS hostname, e.g. "wled-strip.local"
    QString address; // resolved IPv4, e.g. "192.168.1.42"
    quint16 port{80};
};
Q_DECLARE_METATYPE(WledDevice)

// ─────────────────────────────────────────────────────────────────────────────
// WledController — QObject backend exposed to QML.
//
// Properties:
//   isOn       – current power state (read/write via togglePower)
//   brightness – current brightness 0–255 (read/write via setBrightness)
//   targetIp   – active device IP:port string (writable from QML)
//   devices    – list of discovered devices (read from QML)
//   busy       – true while an HTTP request is in-flight
//   statusMessage – human-readable last status/error
// ─────────────────────────────────────────────────────────────────────────────
class MdnsDiscovery; // forward-declared; defined in mdnsdiscovery.h

class WledController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool isOn       READ isOn       NOTIFY isOnChanged)
    Q_PROPERTY(int  brightness READ brightness NOTIFY brightnessChanged)
    Q_PROPERTY(QString targetIp READ targetIp WRITE setTargetIp NOTIFY targetIpChanged)
    Q_PROPERTY(QVariantList devices READ devicesVariant NOTIFY devicesChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(int scrollStep READ scrollStep WRITE setScrollStep NOTIFY scrollStepChanged)

public:
    explicit WledController(QObject *parent = nullptr);
    ~WledController() override;

    bool    isOn()        const { return m_isOn; }
    int     brightness()  const { return m_brightness; }
    QString targetIp()    const { return m_targetIp; }
    bool    busy()        const { return m_busy; }
    QString statusMessage() const { return m_statusMessage; }
    int     scrollStep()  const { return m_scrollStep; }

    // Exposed to QML as a list of maps {name, address, port}.
    QVariantList devicesVariant() const;

public Q_SLOTS:
    void togglePower();
    void setPower(bool on);
    void setBrightness(int value);
    void setTargetIp(const QString &ip);
    void setScrollStep(int value);
    void discoverDevices();

Q_SIGNALS:
    void isOnChanged();
    void brightnessChanged();
    void targetIpChanged();
    void devicesChanged();
    void busyChanged();
    void statusMessageChanged();
    void scrollStepChanged();
    void requestError(const QString &message);

private Q_SLOTS:
    void onDeviceDiscovered(const WledDevice &device);
    void onDiscoveryFinished();

private:
    void sendGet(const QString &path);
    void setStatus(const QString &msg);
    void setBusy(bool b);
    QString baseUrl() const;

    QNetworkAccessManager *m_nam{nullptr};
    MdnsDiscovery         *m_discovery{nullptr};

    QList<WledDevice> m_devices;

    bool    m_isOn{false};
    int     m_brightness{128};
    QString m_targetIp;
    bool    m_busy{false};
    QString m_statusMessage;
    int     m_scrollStep{10};
};
