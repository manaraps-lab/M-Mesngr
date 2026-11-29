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

//  tier 1 own subnet, 2 learned subnets, 3 common router defaults, 4 (wide only) whole private blocks.
//  Wide blocks are cut into /24 pieces so the scanner can run them lazily. Hosts .1-.254 only.
inline QList<Range> autoRanges(quint32 ip, quint32 mask, const QList<quint32>& learned, bool wide) {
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
  if(ip && isPrivate(ip)) {
    int prefix = 0;
    for(quint32 m = mask; m & 0x80000000u; m <<= 1)
      prefix++;
    if(prefix >= 22 && prefix <= 30) {
      const quint32 m = ~quint32(0) << (32 - prefix), net = ip & m;
      out.append({net + 1, (net | ~m) - 1, 1});
    } else {
      addBlock(ip, 1);
    }
  }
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
