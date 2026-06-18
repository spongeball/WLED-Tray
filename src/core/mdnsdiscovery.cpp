#include "mdnsdiscovery.h"

#include <QUdpSocket>
#include <QNetworkInterface>
#include <QHostAddress>
#include <QTimer>

static const QHostAddress kMdnsGroup{QStringLiteral("224.0.0.251")};
static constexpr quint16 kMdnsPort  = 5353;
static constexpr int     kTimeoutMs = 5000;

// ── Tiny DNS helpers ──────────────────────────────────────────────────────────

static quint8 u8(const QByteArray &d, int i)
{
    return static_cast<quint8>(d.at(i));
}

static quint16 u16(const QByteArray &d, int i)
{
    return static_cast<quint16>((u8(d, i) << 8) | u8(d, i + 1));
}

// Parse a DNS name (with pointer compression) at position *pos*.
// *pos* is updated to point past the name (or past the 2-byte pointer).
static QString parseDnsName(const QByteArray &d, int &pos)
{
    QStringList labels;
    int p       = pos;
    bool jumped = false;

    for (int guard = 0; guard < 128 && p >= 0 && p < d.size(); ++guard) {
        const quint8 len = u8(d, p);

        if (len == 0) {                         // end of name
            if (!jumped) pos = p + 1;
            return labels.join(QLatin1Char('.'));
        }

        if ((len & 0xC0) == 0xC0) {             // compression pointer
            if (p + 1 >= d.size()) break;
            if (!jumped) pos = p + 2;
            p      = ((len & 0x3F) << 8) | u8(d, p + 1);
            jumped = true;
        } else {                                 // regular label
            ++p;
            if (p + len > d.size()) break;
            labels.append(QString::fromUtf8(d.mid(p, len)));
            p += len;
        }
    }

    if (!jumped) pos = p;
    return labels.join(QLatin1Char('.'));
}

// Skip a DNS name without storing it (cheaper for records we don't care about)
static void skipDnsName(const QByteArray &d, int &pos)
{
    for (int guard = 0; guard < 128 && pos < d.size(); ++guard) {
        const quint8 len = u8(d, pos);
        if (len == 0)            { ++pos; return; }
        if ((len & 0xC0) == 0xC0) { pos += 2; return; }
        pos += 1 + len;
    }
}

// Build a minimal mDNS PTR query for _wled._tcp.local
static QByteArray buildQuery()
{
    QByteArray q;
    q.reserve(34);

    // 12-byte DNS header: ID=0, Flags=0 (query), QDCOUNT=1, rest=0
    q.append('\x00'); q.append('\x00'); // ID
    q.append('\x00'); q.append('\x00'); // Flags
    q.append('\x00'); q.append('\x01'); // QDCOUNT = 1
    q.append('\x00'); q.append('\x00'); // ANCOUNT = 0
    q.append('\x00'); q.append('\x00'); // NSCOUNT = 0
    q.append('\x00'); q.append('\x00'); // ARCOUNT = 0

    // Question name: _wled._tcp.local  (18 bytes encoded)
    q.append('\x05'); q.append("_wled", 5);  // label "_wled"
    q.append('\x04'); q.append("_tcp",  4);  // label "_tcp"
    q.append('\x05'); q.append("local", 5);  // label "local"
    q.append('\x00');                         // end of name

    // QTYPE = PTR (12), QCLASS = IN (1)
    q.append('\x00'); q.append('\x0c');
    q.append('\x00'); q.append('\x01');

    return q;  // 34 bytes total
}

// ── MdnsDiscovery ─────────────────────────────────────────────────────────────

MdnsDiscovery::MdnsDiscovery(QObject *parent)
    : QObject(parent)
    , m_socket (new QUdpSocket(this))
    , m_timeout(new QTimer(this))
{
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(kTimeoutMs);
    connect(m_timeout, &QTimer::timeout,    this, &MdnsDiscovery::onTimeout);
    connect(m_socket,  &QUdpSocket::readyRead, this, &MdnsDiscovery::onReadyRead);
}

void MdnsDiscovery::startDiscovery()
{
    m_seen.clear();
    m_socket->close();

    // Bind to the mDNS port; ShareAddress lets us coexist with avahi/systemd-resolved
    if (!m_socket->bind(QHostAddress::AnyIPv4, kMdnsPort,
                        QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        Q_EMIT discoveryFinished();
        return;
    }

    // Join multicast group on every usable non-loopback interface
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        const auto f = iface.flags();
        if (f.testFlag(QNetworkInterface::IsUp)
         && f.testFlag(QNetworkInterface::IsRunning)
         && f.testFlag(QNetworkInterface::CanMulticast)
         && !f.testFlag(QNetworkInterface::IsLoopBack))
        {
            m_socket->joinMulticastGroup(kMdnsGroup, iface);
        }
    }

    const QByteArray query = buildQuery();

    // Send the query now, and once more after 500 ms for reliability on Wi-Fi
    m_socket->writeDatagram(query, kMdnsGroup, kMdnsPort);
    QTimer::singleShot(500, this, [this, query]() {
        if (m_timeout->isActive())
            m_socket->writeDatagram(query, kMdnsGroup, kMdnsPort);
    });

    m_timeout->start();
}

void MdnsDiscovery::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        QHostAddress sender;
        quint16 senderPort = 0;
        QByteArray dg(static_cast<int>(m_socket->pendingDatagramSize()), '\0');
        m_socket->readDatagram(dg.data(), dg.size(), &sender, &senderPort);

        // Only process responses arriving on the mDNS port
        if (senderPort != kMdnsPort || dg.size() < 12) continue;

        // QR bit (bit 15 of flags) must be set → this is a response, not a query
        if (!(u16(dg, 2) & 0x8000)) continue;

        const int qdCount = u16(dg, 4);
        const int anCount = u16(dg, 6);
        const int nsCount = u16(dg, 8);
        const int arCount = u16(dg, 10);

        int pos = 12;

        // Skip question section (usually empty in mDNS responses)
        for (int i = 0; i < qdCount && pos < dg.size(); ++i) {
            skipDnsName(dg, pos);
            pos += 4; // QTYPE + QCLASS
        }

        // Scan all resource records for a PTR record mentioning _wled
        QString instanceName;
        const int total = anCount + nsCount + arCount;

        for (int i = 0; i < total && pos < dg.size(); ++i) {
            const QString recName = parseDnsName(dg, pos);
            if (pos + 10 > dg.size()) break;

            const quint16 rtype  = u16(dg, pos);
            pos += 8;               // type(2) + class(2) + ttl(4)
            const quint16 rdlen  = u16(dg, pos);
            pos += 2;
            const int rdStart    = pos;
            pos += rdlen;

            // PTR record whose owner name contains "_wled" → this is our device
            if (rtype == 12 && recName.contains(QLatin1String("_wled"))) {
                int p = rdStart;
                instanceName = parseDnsName(dg, p);
            }
        }

        // We only care about responses that advertise _wled._tcp
        if (instanceName.isEmpty()) continue;

        // The UDP sender address IS the WLED device — no A-record lookup needed.
        // Convert IPv4-mapped IPv6 addresses (::ffff:x.x.x.x) to plain IPv4.
        const QHostAddress v4(sender.toIPv4Address());
        const QString ip = v4.isNull() ? sender.toString() : v4.toString();

        if (ip.isEmpty() || m_seen.contains(ip)) continue;
        m_seen.insert(ip);

        WledDevice dev;
        // Use the first label of the instance name as the display name,
        // e.g. "WLED-strip._wled._tcp.local" → "WLED-strip"
        dev.name    = instanceName.section(QLatin1Char('.'), 0, 0);
        dev.address = ip;
        dev.port    = 80;
        Q_EMIT deviceDiscovered(dev);
    }
}

void MdnsDiscovery::onTimeout()
{
    m_socket->close();
    Q_EMIT discoveryFinished();
}
