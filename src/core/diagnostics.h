//  Diagnostics report: a plain text file the user can review and send when something goes wrong.
//  Contains no messages and no file names; settings values that identify people or folders are left out.
#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <QDateTime>
#include <QFile>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QSysInfo>
#include <QTextStream>
#include <QGuiApplication>
#include <QStyleHints>
#include "definitions.h"
#include "discoveryranges.h"
#include <QCoreApplication>
#include "lmclogging.h"
#include "settings.h"

namespace Diagnostics {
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
  t << "Log file: " << (LmcLogging::fileName().isEmpty() ? QStringLiteral("off") : LmcLogging::fileName()) << "\n\n";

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

  t << "\nSettings (people, folders and identifiers omitted):\n";
  lmcSettings s;
  for(const QString& key : s.allKeys()) {
    static const char* hidden[] = {"name", "id", "pass", "key", "address", "path", "dir", "folder", "mute", "user", "geometry", "state"};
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
