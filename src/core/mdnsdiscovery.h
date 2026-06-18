#pragma once

#include <QObject>
#include <QTimer>
#include "wledcontroller.h" // for WledDevice

// ─────────────────────────────────────────────────────────────────────────────
// MdnsDiscovery — non-blocking mDNS/Zeroconf scanner for "_wled._tcp.local".
//
// Strategy: Qt 6 provides QDnsLookup which can resolve PTR records. We query
// "_wled._tcp.local" PTR, then for each result we resolve SRV + A records to
// get host + port + IPv4 address.
//
// This keeps us dependency-free (no avahi/bonjour C libraries needed).
// ─────────────────────────────────────────────────────────────────────────────
class QDnsLookup;

class MdnsDiscovery : public QObject
{
    Q_OBJECT
public:
    explicit MdnsDiscovery(QObject *parent = nullptr);

    void startDiscovery();

Q_SIGNALS:
    void deviceDiscovered(const WledDevice &device);
    void discoveryFinished();

private Q_SLOTS:
    void onPtrLookupFinished();
    void onSrvLookupFinished(const QString &serviceName);
    void onTimeout();

private:
    void resolveSrv(const QString &serviceName);
    void checkFinished();

    QTimer  *m_timeout{nullptr};
    int      m_pendingLookups{0};
};
