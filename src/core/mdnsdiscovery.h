#pragma once

#include <QObject>
#include <QSet>
#include <QTimer>
#include "wledcontroller.h"

class QUdpSocket;

// ─────────────────────────────────────────────────────────────────────────────
// MdnsDiscovery — sends a raw mDNS PTR query for "_wled._tcp.local" over UDP
// multicast (224.0.0.251:5353) and collects responses.
//
// Why not QDnsLookup?
//   QDnsLookup forwards to the system stub resolver (systemd-resolved / glibc).
//   Most resolvers do NOT perform mDNS service discovery PTR lookups; they only
//   handle regular unicast DNS. Direct UDP multicast is the only reliable path.
//
// Why not avahi/bonjour C libraries?
//   Zero extra dependencies — we only need Qt6::Network (already linked).
// ─────────────────────────────────────────────────────────────────────────────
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
    void onReadyRead();
    void onTimeout();

private:
    QUdpSocket   *m_socket {nullptr};
    QTimer       *m_timeout{nullptr};
    QSet<QString> m_seen;           // dedup by IP within one scan
};
