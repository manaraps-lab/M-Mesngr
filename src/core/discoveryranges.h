//  Discovery targets for networks that do not forward broadcast/multicast (several subnets / VLANs).
//  Announcements are also sent directly (unicast) to every host of the listed ranges.
#ifndef DISCOVERYRANGES_H
#define DISCOVERYRANGES_H

#include <QFile>
#include <QHostAddress>
#include <QList>
#include <QPair>
#include <QStringList>
#include <QTextStream>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QMutex>
#include <QMutexLocker>

namespace DiscoveryRanges {

//  "192.168.10.0/24", "10.0.5.0/25" or a single "192.168.20.7". Hosts only (no network/broadcast
//  address of a range). Ranges larger than maxHosts, malformed entries and duplicates are skipped.
inline QList<QHostAddress> expand(const QStringList& specs, int maxTotal = 2048, int maxPerRange = 1022) {
  QList<QHostAddress> out;
  for(const QString& raw : specs) {
    const QString spec = raw.trimmed();
    if(spec.isEmpty() || spec.startsWith('#'))
      continue;
    const QStringList parts = spec.split('/');
    const QString baseText = parts.value(0).trimmed();
    QHostAddress base(baseText);
    if(baseText.count('.') != 3 || base.isNull() || base.protocol() != QAbstractSocket::IPv4Protocol)
      continue;
    const quint32 ip = base.toIPv4Address();
    if(parts.size() == 1) {
      if(!out.contains(base) && out.size() < maxTotal)
        out.append(base);
      continue;
    }
    bool ok = false;
    const int prefix = parts.value(1).trimmed().toInt(&ok);
    if(!ok || prefix < 16 || prefix > 30)
      continue;
    const quint32 mask = ~quint32(0) << (32 - prefix);
    const quint32 net = ip & mask, bcast = net | ~mask;
    if(int(bcast - net) - 1 > maxPerRange)
      continue;
    for(quint32 a = net + 1; a < bcast && out.size() < maxTotal; a++) {
      QHostAddress h(a);
      if(!out.contains(h))
        out.append(h);
    }
  }
  return out;
}


//  Zero-configuration scan plan: inclusive host ranges, most likely first.
struct Range { quint32 first; quint32 last; int tier; };

inline bool isPrivate(quint32 a) {
  return (a >> 24) == 10 || (a >> 20) == 0xAC1 || (a >> 16) == 0xC0A8;
}

//  An address with its netmask (one adapter, or one routing-table row).
struct Net { quint32 ip; quint32 mask; };

inline int prefixOf(quint32 mask) {
  int prefix = 0;
  for(quint32 m = mask; m & 0x80000000u; m <<= 1)
    prefix++;
  return prefix;
}

//  tier 1 own subnet (and the subnets of the computer's other adapters), 2 learned subnets, 3 common router defaults, 4 (wide only) whole private blocks.
//  Wide blocks are cut into /24 pieces so the scanner can run them lazily. Hosts .1-.254 only.
inline QList<Range> autoRanges(quint32 ip, quint32 mask, const QList<quint32>& learned, bool wide,
                               const QList<Net>& extra = QList<Net>()) {
  QList<Range> out;
  auto have = [&](quint32 f, quint32 l) {
    for(const Range& r : out)
      if(f >= r.first && l <= r.last)
        return true;
    return false;
  };
  auto addBlock = [&](quint32 base, int tier) {
    base &= 0xFFFFFF00u;
    if(!have(base + 1, base + 254))
      out.append({base + 1, base + 254, tier});
  };
  auto addOwn = [&](quint32 a, quint32 m) {
    if(!a || !isPrivate(a))
      return;
    const int prefix = prefixOf(m);
    if(prefix >= 22 && prefix <= 30) {
      const quint32 mm = ~quint32(0) << (32 - prefix), net = a & mm;
      if(!have(net + 1, (net | ~mm) - 1))
        out.append({net + 1, (net | ~mm) - 1, 1});
    } else {
      addBlock(a, 1);
    }
  };
  addOwn(ip, mask);
  for(const Net& n : extra)
    addOwn(n.ip, n.mask);
  for(quint32 l : learned)
    if(isPrivate(l))
      addBlock(l, 2);
  static const quint32 common[] = {0xC0A85800u, 0xC0A80000u, 0xC0A80100u, 0xC0A86400u, 0x0A000000u,
                                   0x0A000100u, 0x0A010100u, 0x0A0A0A00u, 0xAC100000u, 0xC0A80A00u,
                                   0xC0A80200u, 0xC0A80300u, 0xC0A80500u};
  for(quint32 c : common)
    addBlock(c, 3);
  if(wide) {
    QList<quint32> blocks16;
    if(ip && ((ip >> 24) == 10 || (ip >> 20) == 0xAC1))
      blocks16 << (ip & 0xFFFF0000u);
    blocks16 << 0xC0A80000u << 0x0A000000u << 0xAC100000u;
    for(quint32 b : blocks16)
      for(quint32 i = 0; i < 256; i++)
        addBlock(b + (i << 8), 4);
  }
  return out;
}


//  Reads the output of "route print -4" (Windows). Returns the private networks the computer has a route to
//  (prefix /22 to /30: larger ones are left to the wide scan) and, in *defaultGateway, the gateway of the default route.
inline QList<Net> parseRoutes(const QString& text, quint32* defaultGateway = nullptr) {
  static const QRegularExpression quad(QStringLiteral("^\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}$"));
  QList<Net> out;
  for(const QString& line : text.split('\n')) {
    const QStringList t = line.simplified().split(' ', Qt::SkipEmptyParts);
    if(t.size() < 4 || !quad.match(t[0]).hasMatch() || !quad.match(t[1]).hasMatch())
      continue;
    const QHostAddress dest(t[0]), mask(t[1]);
    if(dest.isNull() || mask.isNull())
      continue;
    const quint32 d = dest.toIPv4Address(), m = mask.toIPv4Address();
    if(d == 0 && m == 0) {
      if(defaultGateway && quad.match(t[2]).hasMatch())
        *defaultGateway = QHostAddress(t[2]).toIPv4Address();
      continue;
    }
    const int prefix = prefixOf(m);
    if(prefix < 22 || prefix > 30 || (m << prefixOf(m)) != 0 || !isPrivate(d))
      continue;
    const Net n{d & m, m};
    bool dup = false;
    for(const Net& e : out)
      dup = dup || (e.ip == n.ip && e.mask == n.mask);
    if(!dup)
      out.append(n);
  }
  return out;
}

//  Reads the output of "arp -a" (Windows): private unicast neighbours the computer has talked to.
inline QList<quint32> parseArp(const QString& text) {
  static const QRegularExpression quad(QStringLiteral("^\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}$"));
  static const QRegularExpression mac(QStringLiteral("^([0-9a-fA-F]{2}[-:]){5}[0-9a-fA-F]{2}$"));
  QList<quint32> out;
  for(const QString& line : text.split('\n')) {
    const QStringList t = line.simplified().split(' ', Qt::SkipEmptyParts);
    if(t.size() < 2 || !quad.match(t[0]).hasMatch() || !mac.match(t[1]).hasMatch())
      continue;
    const QString m = t[1].toLower();
    if(m.startsWith(QLatin1String("ff-ff")) || m.startsWith(QLatin1String("01-00-5e")))
      continue;   // broadcast / multicast entries
    const quint32 a = QHostAddress(t[0]).toIPv4Address();
    if(a && isPrivate(a) && (a & 0xFF) != 0xFF && (a & 0xFF) != 0 && !out.contains(a))
      out.append(a);
  }
  return out;
}

//  What the discovery layer found out about the networks, for the diagnostics report. Written by the network
//  thread, read by the window: guarded.
inline QMutex& notesMutex() {
  static QMutex m;
  return m;
}
inline QString& notesStore() {
  static QString n;
  return n;
}
inline void setNotes(const QString& text) {
  QMutexLocker lock(&notesMutex());
  notesStore() = text;
}
inline QString notes() {
  QMutexLocker lock(&notesMutex());
  return notesStore();
}

//  Per-user copy of the list (no administrator rights needed to edit it).
inline QString userFilePath() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/networks.txt");
}

//  One range per line; '#' starts a comment.
inline QStringList readFile(const QString& path) {
  QStringList lines;
  QFile f(path);
  if(!f.open(QIODevice::ReadOnly | QIODevice::Text))
    return lines;
  QTextStream in(&f);
  while(!in.atEnd()) {
    QString l = in.readLine();
    const int c = l.indexOf('#');
    if(c >= 0)
      l = l.left(c);
    l = l.trimmed();
    if(!l.isEmpty())
      lines << l;
  }
  return lines;
}

}  // namespace DiscoveryRanges

#endif
