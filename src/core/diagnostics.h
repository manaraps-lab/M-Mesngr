//  Diagnostics report: a plain text file the user can review and send when something goes wrong.
//  Contains no messages and no file names; settings values that identify people or folders are left out.
#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <QDateTime>
#include <QFile>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QTcpSocket>
#include <QEventLoop>
#include <QTimer>
#include <QSet>
#include <memory>
#include <QSysInfo>
#include <QTextStream>
#include <QGuiApplication>
#include <QStyleHints>
#include "definitions.h"
#include "discoveryranges.h"
#include <QCoreApplication>
#include "lmclogging.h"
#include "crashguard.h"
#include "stdlocation.h"
#include "settings.h"

namespace Diagnostics {

//  Addresses of devices seen this session; filled by the main window as people appear.
inline QSet<QString>& seenPeers() {
  static QSet<QString> peers;
  return peers;
}

//  Tries a TCP connection to every seen device at once (3.5 s limit; Windows needs ~2 s to report a refusal) and explains each result.
//  A successful connect proves the path from THIS device to that one; the other device's own report
//  proves the opposite direction.
inline QString reachabilitySection() {
  QString out;
  QTextStream t(&out);
  lmcSettings st;
  int port = st.value(IDS_TCPPORT, IDS_TCPPORT_VAL).toString().trimmed().toInt();
  if(port <= 0)
    port = IDS_TCPPORT_LEGACY_VAL;  // default: the same fixed port as the legacy protocol
  t << "\nReachability from this device (TCP port " << port << "):\n";
  const QList<QString> peers = seenPeers().values();
  if(peers.isEmpty()) {
    t << "  no other device has been seen yet\n";
    return out;
  }
  QList<QNetworkAddressEntry> mine;
  for(const QNetworkInterface& ni : QNetworkInterface::allInterfaces()) {
    if(!(ni.flags() & QNetworkInterface::IsUp) || (ni.flags() & QNetworkInterface::IsLoopBack))
      continue;
    for(const QNetworkAddressEntry& e : ni.addressEntries())
      if(e.ip().protocol() == QAbstractSocket::IPv4Protocol)
        mine << e;
  }
  QList<std::shared_ptr<QTcpSocket>> socks;
  QList<QString> results;
  QEventLoop loop;
  int pending = peers.size();
  for(int i = 0; i < peers.size(); i++) {
    results << QStringLiteral("timeout (no answer: packets dropped, or device off)");
    std::shared_ptr<QTcpSocket> s(new QTcpSocket());
    socks << s;
    QObject::connect(s.get(), &QTcpSocket::connected, &loop, [&, i]() {
      results[i] = QStringLiteral("connected");
      if(--pending == 0) loop.quit();
    });
    QObject::connect(s.get(), &QTcpSocket::errorOccurred, &loop, [&, i, s_ = s.get()](QAbstractSocket::SocketError e) {
      if(e == QAbstractSocket::ConnectionRefusedError)
        results[i] = QStringLiteral("refused (device reachable, program not listening or blocked by its firewall)");
      else if(e == QAbstractSocket::NetworkError)
        results[i] = QStringLiteral("unreachable (no route / rejected by router)");
      else
        results[i] = QStringLiteral("error: ") + s_->errorString();
      if(--pending == 0) loop.quit();
    });
    s->connectToHost(QHostAddress(peers.at(i)), quint16(port));
  }
  QTimer::singleShot(3500, &loop, &QEventLoop::quit);
  loop.exec();
  for(int i = 0; i < peers.size(); i++) {
    const QHostAddress a(peers.at(i));
    bool same = false;
    for(const QNetworkAddressEntry& e : mine)
      if(a.isInSubnet(e.ip(), e.prefixLength()))
        same = true;
    t << "  " << peers.at(i) << "  "
      << (a.isLoopback() ? "this device" : same ? "same subnet" : "DIFFERENT subnet (routed)") << "  ->  " << results.at(i)
      << "\n";
    socks.at(i)->abort();
  }
  t << "  (If devices on the other side show 'timeout' here AND this device shows 'timeout' in THEIR report,\n"
       "   the router blocks both directions and needs a forward rule between the two networks.)\n";
  return out;
}
inline QString report() {
  QString out;
  QTextStream t(&out);
  t << "MANARA Messenger diagnostics\n";
  t << "Created: " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
  t << "Version: " << IDA_VERSION << "\n";
  t << "Qt: " << qVersion() << "\n";
  t << "OS: " << QSysInfo::prettyProductName() << " (" << QSysInfo::currentCpuArchitecture() << ")\n";
  t << "System colour scheme: "
    << (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark ? "dark" : "light") << "\n";
  t << "Log file: " << (LmcLogging::fileName().isEmpty() ? QStringLiteral("off") : LmcLogging::fileName()) << "\n";
  t << "\nDiscovery details:\n  " << (DiscoveryRanges::notes().isEmpty() ? QStringLiteral("no scan has run yet\n") : DiscoveryRanges::notes().trimmed().replace('\n', QStringLiteral("\n  ")) + QLatin1Char('\n'));
  t << "Previous run exited cleanly: " << (CrashGuard::previousRunEndedBadly() ? "no" : "yes") << "\n";
  const QStringList crashes = CrashGuard::recentCrashNotes(StdLocation::logDir());
  t << "Recorded crashes: " << (crashes.isEmpty() ? QStringLiteral("none") : QStringLiteral("\n  ") + crashes.join(QStringLiteral("\n  "))) << "\n\n";

  t << "Discovery ranges file (next to the program): " << QCoreApplication::applicationDirPath() << "/networks.txt\n";
  t << "Discovery ranges file (per user): " << DiscoveryRanges::userFilePath() << "\n";
  t << "Discovery ranges in use: "
    << (DiscoveryRanges::readFile(QCoreApplication::applicationDirPath() + "/networks.txt").size() +
        DiscoveryRanges::readFile(DiscoveryRanges::userFilePath()).size()) << " entries in files\n\n";
  { lmcSettings st; t << "Discovery: automatic scan of private subnets (no configuration). Learned subnets: "
      << st.value("Discovery/Learned").toString() << "\n\n"; }
  t << "Network interfaces (running, non-loopback):\n";
  for(const QNetworkInterface& ni : QNetworkInterface::allInterfaces()) {
    const auto f = ni.flags();
    if(!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack))
      continue;
    t << "  " << ni.humanReadableName() << ":";
    for(const QNetworkAddressEntry& e : ni.addressEntries())
      if(e.ip().protocol() == QAbstractSocket::IPv4Protocol)
        t << " " << e.ip().toString() << "/" << e.prefixLength();
    t << "\n";
  }

  t << reachabilitySection();

  t << "\nSettings (people, folders and identifiers omitted):\n";
  lmcSettings s;
  for(const QString& key : s.allKeys()) {
    static const char* hidden[] = {"name", "id", "pass", "key", "address", "path", "dir", "folder", "mute", "user", "geometry", "state", "lock"};
    bool skip = false;
    for(const char* h : hidden)
      if(key.contains(QLatin1String(h), Qt::CaseInsensitive))
        skip = true;
    if(!skip)
      t << "  " << key << " = " << s.value(key).toString() << "\n";
  }
  return out;
}

inline bool save(const QString& path) {
  QFile f(path);
  if(!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
    return false;
  f.write(report().toUtf8());
  return true;
}
}  // namespace Diagnostics

#endif
