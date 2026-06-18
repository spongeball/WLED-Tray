#include "mdnsdiscovery.h"

#include <QDnsLookup>
#include <QHostInfo>
#include <QTimer>

// mDNS multicast uses the system resolver pointed at 224.0.0.251:5353.
// QDnsLookup on Linux uses the system stub resolver (e.g. systemd-resolved),
// which transparently handles .local mDNS PTR queries via nss-mdns / avahi.
// No extra library is required when the host runs a standard mDNS daemon.

static constexpr int kDiscoveryTimeoutMs = 5000; // 5 s

MdnsDiscovery::MdnsDiscovery(QObject *parent)
    : QObject(parent)
    , m_timeout(new QTimer(this))
{
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(kDiscoveryTimeoutMs);
    connect(m_timeout, &QTimer::timeout, this, &MdnsDiscovery::onTimeout);
}

void MdnsDiscovery::startDiscovery()
{
    m_pendingLookups = 0;
    m_timeout->start();

    // PTR query: "_wled._tcp.local" → list of instance names
    auto *ptr = new QDnsLookup(QDnsLookup::PTR,
                               QStringLiteral("_wled._tcp.local"),
                               this);
    ++m_pendingLookups;
    connect(ptr, &QDnsLookup::finished, this, &MdnsDiscovery::onPtrLookupFinished);
    ptr->lookup();
}

void MdnsDiscovery::onPtrLookupFinished()
{
    auto *ptr = qobject_cast<QDnsLookup *>(sender());
    if (!ptr) return;
    --m_pendingLookups;

    if (ptr->error() == QDnsLookup::NoError) {
        const auto records = ptr->pointerRecords();
        for (const auto &rec : records) {
            resolveSrv(rec.name());
        }
    }
    ptr->deleteLater();
    checkFinished();
}

void MdnsDiscovery::resolveSrv(const QString &serviceName)
{
    // SRV query: "wled-xxxx._wled._tcp.local" → host + port
    auto *srv = new QDnsLookup(QDnsLookup::SRV, serviceName, this);
    ++m_pendingLookups;
    connect(srv, &QDnsLookup::finished, this, [this, serviceName]() {
        onSrvLookupFinished(serviceName);
    });
    srv->lookup();
}

void MdnsDiscovery::onSrvLookupFinished(const QString &serviceName)
{
    auto *srv = qobject_cast<QDnsLookup *>(sender());
    if (!srv) return;
    --m_pendingLookups;

    if (srv->error() == QDnsLookup::NoError) {
        const auto records = srv->serviceRecords();
        for (const auto &rec : records) {
            const QString host = rec.target();
            const quint16 port = rec.port();

            // Resolve hostname → IPv4 via QHostInfo (async, non-blocking)
            ++m_pendingLookups;
            QHostInfo::lookupHost(host, this, [this, host, port, serviceName](const QHostInfo &info) {
                --m_pendingLookups;
                if (info.error() == QHostInfo::NoError && !info.addresses().isEmpty()) {
                    WledDevice dev;
                    // Derive a human-readable name from the instance part of the service name
                    dev.name    = serviceName.section(QLatin1Char('.'), 0, 0);
                    dev.address = info.addresses().constFirst().toString();
                    dev.port    = port;
                    Q_EMIT deviceDiscovered(dev);
                }
                checkFinished();
            });
        }
    }
    srv->deleteLater();
    checkFinished();
}

void MdnsDiscovery::onTimeout()
{
    // Treat timeout as natural end of discovery window
    m_pendingLookups = 0;
    Q_EMIT discoveryFinished();
}

void MdnsDiscovery::checkFinished()
{
    if (m_pendingLookups <= 0 && m_timeout->isActive()) {
        m_timeout->stop();
        Q_EMIT discoveryFinished();
    }
}
