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
