// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "linkinfo.h"

#include <QHostAddress>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>

namespace LinkInfo {

int localNetType(const QString& address) {
  const QHostAddress wanted(address);
  if(wanted.isNull())
    return NetUnknown;
  const QList<QNetworkInterface> all = QNetworkInterface::allInterfaces();
  for(const QNetworkInterface& ni : all) {
    for(const QNetworkAddressEntry& e : ni.addressEntries()) {
      if(e.ip() != wanted)
        continue;
      switch(ni.type()) {
      case QNetworkInterface::Wifi:
        return NetWifi;
      case QNetworkInterface::Ethernet:
        return NetWired;
      default:
        return NetUnknown;
      }
    }
  }
  return NetUnknown;
}

int qualityLevel(int rttMs) {
  if(rttMs < 0)
    return 0;
  if(rttMs <= 20)
    return 4;
  if(rttMs <= 60)
    return 3;
  if(rttMs <= 150)
    return 2;
  return 1;
}

int smoothRtt(int previousMs, int sampleMs) {
  if(sampleMs < 0)
    return previousMs;
  if(previousMs < 0)
    return sampleMs;
  return (previousMs * 3 + sampleMs) / 4;
}

int parseNetType(const QString& value) {
  bool ok = false;
  const int v = value.toInt(&ok);
  return (ok && v >= NetWired && v <= NetWifi) ? v : NetUnknown;
}

} // namespace LinkInfo
