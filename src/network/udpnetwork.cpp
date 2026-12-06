// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "udpnetwork.h"
#include <QCoreApplication>
#include "core/discoveryranges.h"
#include <QUdpSocket>
#include <QTimer>
#include <QDateTime>
#include <QNetworkAddressEntry>
#include <QProcess>
#include <algorithm>
#include "core/lmccategories.h"
#include "core/shared.h"
#include "core/settings.h"
#include "core/crypto.h"

lmcUdpNetwork::lmcUdpNetwork(void) {
  pUdpReceiver = new QUdpSocket(this);
  pUdpSender = new QUdpSocket(this);
  localId = QString();
  canReceive = false;
  isRunning = false;
  pCrypto = NULL;
  ipAddress = QHostAddress::Any;
  subnetMask = QHostAddress::Any;
  defBroadcast = QHostAddress::Broadcast;
  broadcastList.clear();
  connect(pUdpSender, &QIODevice::readyRead, this, &lmcUdpNetwork::processSenderDatagrams);
  scanRange = 0;
  scanNext = 0;
  rescanCount = 0;
  scanTimer = new QTimer(this);
  scanTimer->setInterval(50);
  connect(scanTimer, &QTimer::timeout, this, &lmcUdpNetwork::scanTick);
  rescanTimer = new QTimer(this);
  rescanTimer->setInterval(60 * 1000);
  connect(rescanTimer, &QTimer::timeout, this, &lmcUdpNetwork::rescan);
}

lmcUdpNetwork::~lmcUdpNetwork(void) {
}

void lmcUdpNetwork::init(int nPort) {
  pSettings = new lmcSettings();
  nUdpPort = nPort;
  multicastAddress = QHostAddress(pSettings->value(IDS_MULTICAST, IDS_MULTICAST_VAL).toString());
  int size = pSettings->beginReadArray(IDS_BROADCASTHDR);
  for(int index = 0; index < size; index++) {
    pSettings->setArrayIndex(index);
    QHostAddress address = QHostAddress(pSettings->value(IDS_BROADCAST).toString());
    if(!broadcastList.contains(address))
      broadcastList.append(address);
  }
  pSettings->endArray();
  for(const QString& t : pSettings->value("Discovery/Peers").toString().split(',', Qt::SkipEmptyParts)) {
    const QHostAddress a(t.trimmed());
    if(!a.isNull() && a.protocol() == QAbstractSocket::IPv4Protocol && DiscoveryRanges::isPrivate(a.toIPv4Address()) &&
       knownPeers.size() < 64)
      knownPeers.insert(a.toIPv4Address());
  }
  addDiscoveryTargets();
  if(learnedNets.isEmpty())
    for(const QString& t : pSettings->value("Discovery/Learned").toString().split(',', Qt::SkipEmptyParts)) {
      const QHostAddress a(t.trimmed());
      if(!a.isNull() && a.protocol() == QAbstractSocket::IPv4Protocol && DiscoveryRanges::isPrivate(a.toIPv4Address()))
        learnedNets << (a.toIPv4Address() & 0xFFFFFF00u);
    }
}

//  Own subnet (so discovery also works where multicast/broadcast is filtered) plus the
//  ranges listed in the settings ("Discovery/Ranges", comma separated) and in networks.txt
//  next to the program (one range per line).
void lmcUdpNetwork::addDiscoveryTargets(void) {
  QStringList specs;
  specs << pSettings->value(IDS_DISCOVERY_RANGES).toString().split(',', Qt::SkipEmptyParts);
  specs << DiscoveryRanges::readFile(QCoreApplication::applicationDirPath() + "/networks.txt");
  specs << DiscoveryRanges::readFile(DiscoveryRanges::userFilePath());
  if(!ipAddress.isNull() && !subnetMask.isNull()) {
    const quint32 mask = subnetMask.toIPv4Address();
    int prefix = 0;
    for(quint32 m = mask; m & 0x80000000u; m <<= 1)
      prefix++;
    if(prefix >= 22 && prefix <= 30)
      specs << (QHostAddress(ipAddress.toIPv4Address() & mask).toString() + "/" + QString::number(prefix));
  }
  int added = 0;
  for(const QHostAddress& a : DiscoveryRanges::expand(specs)) {
    if(a == ipAddress || broadcastList.contains(a))
      continue;
    broadcastList.append(a);
    added++;
  }
  //  peers remembered from earlier runs: reconnect at once, without waiting for a scan to reach them
  for(quint32 p : knownPeers) {
    const QHostAddress h(p);
    if(h != ipAddress && !broadcastList.contains(h)) {
      broadcastList.append(h);
      added++;
    }
  }
  qCInfo(lmcNetUdp(), "Discovery: %d direct targets added (%d range entries)", added, int(specs.size()));
}

bool lmcUdpNetwork::addDirectTarget(const QHostAddress& address) {
  if(address.isNull() || address.protocol() != QAbstractSocket::IPv4Protocol || address == ipAddress ||
     broadcastList.contains(address))
    return false;
  broadcastList.append(address);
  qCInfo(lmcNetUdp(), "Discovery: direct target %s added by the user", qPrintable(address.toString()));
  return true;
}

void lmcUdpNetwork::start(void) {
  //	start receiving datagrams
  canReceive = startReceiving();
  isRunning = true;
}

void lmcUdpNetwork::suspend(void) {
  disconnect(pUdpReceiver, &QIODevice::readyRead, this, &lmcUdpNetwork::processPendingDatagrams);
  if(pUdpReceiver->state() == QAbstractSocket::BoundState) {
    qCInfo(lmcNetUdp(), "%s",
           qPrintable("Leaving multicast group " + multicastAddress.toString() + " on interface " +
                      multicastInterface.humanReadableName()));
    bool left = pUdpReceiver->leaveMulticastGroup(multicastAddress, multicastInterface);
    pUdpReceiver->close();
    qCInfo(lmcNetUdp(), "%s", (left ? "Success" : "Failed"));
  }
  if(pUdpSender->isOpen())
    pUdpSender->close();
  isRunning = false;
}

void lmcUdpNetwork::stop(void) {
  suspend();
}

void lmcUdpNetwork::setLocalId(QString* lpszLocalId) {
  localId = *lpszLocalId;
}

void lmcUdpNetwork::setCrypto(lmcCrypto* pCrypto) {
  this->pCrypto = pCrypto;
}

void lmcUdpNetwork::sendBroadcast(QString* lpszData) {
  if(!isRunning) {
    qCWarning(lmcNetUdp(), "UDP server not running. Broadcast not sent");
    return;
  }

  QByteArray datagram = lpszData->toUtf8();
  lastDatagram = datagram;
  if(!rescanTimer->isActive()) {
    rescanTimer->start();
    startScan(true);
  }
  sendDatagram(multicastAddress, datagram);
  for(int index = 0; index < broadcastList.count(); index++) {
    sendDatagram(broadcastList.at(index), datagram);
  }
}

void lmcUdpNetwork::settingsChanged(void) {
  QHostAddress address = QHostAddress(pSettings->value(IDS_MULTICAST, IDS_MULTICAST_VAL).toString());
  if(multicastAddress != address) {
    if(pUdpReceiver->state() == QAbstractSocket::BoundState) {
      qCInfo(lmcNetUdp(), "%s",
             qPrintable("Leaving multicast group " + multicastAddress.toString() + " on interface " +
                        multicastInterface.humanReadableName()));
      bool left = pUdpReceiver->leaveMulticastGroup(multicastAddress, multicastInterface);
      qCInfo(lmcNetUdp(), "%s", (left ? "Success" : "Failed"));
    }
    multicastAddress = address;
    qCInfo(lmcNetUdp(), "%s",
           qPrintable("Joining multicast group " + multicastAddress.toString() + " on interface " +
                      multicastInterface.humanReadableName()));
    bool joined = pUdpReceiver->joinMulticastGroup(multicastAddress, multicastInterface);
    qCInfo(lmcNetUdp(), "%s", (joined ? "Success" : "Failed"));
  }
  broadcastList.clear();
  broadcastList.append(defBroadcast);
  int size = pSettings->beginReadArray(IDS_BROADCASTHDR);
  for(int index = 0; index < size; index++) {
    pSettings->setArrayIndex(index);
    QHostAddress address = QHostAddress(pSettings->value(IDS_BROADCAST).toString());
    if(!broadcastList.contains(address))
      broadcastList.append(address);
  }
  pSettings->endArray();
  addDiscoveryTargets();
}

void lmcUdpNetwork::setMulticastInterface(const QNetworkInterface& networkInterface) {
  multicastInterface = networkInterface;
}

void lmcUdpNetwork::setIPAddress(const QString& szAddress, const QString& szSubnet) {
  ipAddress = QHostAddress(szAddress);
  subnetMask = QHostAddress(szSubnet);
  setDefaultBroadcast();
  if(!broadcastList.contains(defBroadcast))
    broadcastList.append(defBroadcast);
  addDiscoveryTargets();
}

void lmcUdpNetwork::processPendingDatagrams(void) {
  drain(pUdpReceiver, true);
}

//  Replies to our own scan packets arrive on the sender socket (the router's connection tracking lets them in
//  even where it forbids new traffic towards us), so that socket is read too.
void lmcUdpNetwork::processSenderDatagrams(void) {
  drain(pUdpSender, false);
}

void lmcUdpNetwork::drain(QUdpSocket* socket, bool replyToSource) {
  while(socket->hasPendingDatagrams()) {
    QByteArray datagram;
    datagram.resize(socket->pendingDatagramSize());
    QHostAddress address;
    quint16 port = 0;
    socket->readDatagram(datagram.data(), datagram.size(), &address, &port);
    learnSender(address);

    //  One-way networks (Wi-Fi hotspot clients that may open connections towards the cable LAN but not the
    //  other way round): answer a datagram from a foreign subnet straight back to its source address and port.
    //  That reply travels along the path the sender opened, so it reaches a host we cannot dial ourselves.
    bool ok = false;
    const quint32 a = address.toIPv4Address(&ok);
    if(replyToSource && ok && port && !lastDatagram.isEmpty() && a != ipAddress.toIPv4Address() &&
       ipAddress.protocol() == QAbstractSocket::IPv4Protocol && subnetMask.protocol() == QAbstractSocket::IPv4Protocol &&
       (a & subnetMask.toIPv4Address()) != (ipAddress.toIPv4Address() & subnetMask.toIPv4Address())) {
      const qint64 now = QDateTime::currentMSecsSinceEpoch();
      if(now - lastReply.value(a, 0) > 20000) {
        if(lastReply.size() > 4096)
          lastReply.clear();
        lastReply.insert(a, now);
        socket->writeDatagram(lastDatagram, address, port);
      }
    }

    QString szAddress = address.toString();
    parseDatagram(&szAddress, datagram);
  }
}

//  Zero configuration: the announcement is sent, slowly, straight to every host of the likely private
//  subnets (own subnet, subnets learned from peers, common router defaults and, now and then, the whole
//  private blocks). It needs nothing configured on the devices or the router, but the router must route
//  the traffic between the subnets and the firewalls must let it through.
void lmcUdpNetwork::startScan(bool wide) {
  const quint32 ip = ipAddress.protocol() == QAbstractSocket::IPv4Protocol ? ipAddress.toIPv4Address() : 0;
  const quint32 mask = subnetMask.protocol() == QAbstractSocket::IPv4Protocol ? subnetMask.toIPv4Address() : 0;
  refreshLocalNetworks();
  refreshOsHints();
  scanPlan = DiscoveryRanges::autoRanges(ip, mask, learnedNets, wide, extraNets);
  scanRange = 0;
  scanNext = scanPlan.isEmpty() ? 0 : scanPlan.first().first;
  qCInfo(lmcNetUdp(), "Discovery scan started (%s): %d ranges", wide ? "wide" : "quick", int(scanPlan.size()));
  publishNotes(wide);
  scanTimer->start();
}

void lmcUdpNetwork::publishNotes(bool wide) {
  QStringList other;
  for(const DiscoveryRanges::Net& n : extraNets)
    other << QHostAddress(n.ip & n.mask).toString() + "/" + QString::number(DiscoveryRanges::prefixOf(n.mask));
  QStringList peers;
  for(quint32 p : knownPeers)
    peers << QHostAddress(p).toString();
  std::sort(peers.begin(), peers.end());
  QString t;
  t += "Discovery scan: " + QString(wide ? "wide" : "quick") + ", " + QString::number(scanPlan.size()) + " ranges\n";
  t += "Other adapters scanned: " + (other.isEmpty() ? QString("none") : other.join(", ")) + "\n";
  t += "Learned subnets: " + (learnedNets.isEmpty() ? QString("none") : learnedSubnets().join(", ")) + "\n";
  t += "Remembered remote peers: " + (peers.isEmpty() ? QString("none") : peers.join(", ")) + "\n";
  DiscoveryRanges::setNotes(t);
}

void lmcUdpNetwork::rescan(void) {
  rescanCount++;
  startScan(rescanCount % 20 == 0);
}

void lmcUdpNetwork::scanTick(void) {
  if(!isRunning || lastDatagram.isEmpty()) {
    scanTimer->stop();
    return;
  }
  const quint32 self = ipAddress.protocol() == QAbstractSocket::IPv4Protocol ? ipAddress.toIPv4Address() : 0;
  for(int n = 0; n < 40;) {
    if(scanRange >= scanPlan.size()) {
      scanTimer->stop();
      qCInfo(lmcNetUdp(), "Discovery scan finished");
      return;
    }
    const DiscoveryRanges::Range& r = scanPlan.at(scanRange);
    if(scanNext > r.last) {
      scanRange++;
      if(scanRange < scanPlan.size())
        scanNext = scanPlan.at(scanRange).first;
      continue;
    }
    const quint32 a = scanNext++;
    if(a == self)
      continue;
    pUdpSender->writeDatagram(lastDatagram.constData(), lastDatagram.size(), QHostAddress(a), nUdpPort);
    n++;
  }
}

//  A datagram from a private subnet other than ours: remember it so the next scans start there.
void lmcUdpNetwork::learnSender(const QHostAddress& from) {
  bool ok = false;
  const quint32 a = from.toIPv4Address(&ok);
  if(!ok || !DiscoveryRanges::isPrivate(a))
    return;
  learnNet(a & 0xFFFFFF00u);
  if(!isLocalAddress(a))
    rememberPeer(a);
}

//  Own subnet or the subnet of one of the computer's other adapters.
bool lmcUdpNetwork::isLocalAddress(quint32 a) const {
  if(ipAddress.protocol() == QAbstractSocket::IPv4Protocol && subnetMask.protocol() == QAbstractSocket::IPv4Protocol &&
     (a & subnetMask.toIPv4Address()) == (ipAddress.toIPv4Address() & subnetMask.toIPv4Address()))
    return true;
  for(const DiscoveryRanges::Net& n : extraNets)
    if((a & n.mask) == (n.ip & n.mask))
      return true;
  return false;
}

//  A peer outside our subnets answered: keep its address (also across restarts) and announce to it directly.
void lmcUdpNetwork::rememberPeer(quint32 a) {
  if(knownPeers.contains(a) || knownPeers.size() >= 64)
    return;
  knownPeers.insert(a);
  addDirectTarget(QHostAddress(a));
  QStringList l;
  for(quint32 p : knownPeers)
    l << QHostAddress(p).toString();
  pSettings->setValue("Discovery/Peers", l.join(','));
  qCInfo(lmcNetUdp(), "Discovery: remembered peer %s", qPrintable(QHostAddress(a).toString()));
}

//  Every other active private adapter (for example cable and Wi-Fi at the same time) is scanned too.
void lmcUdpNetwork::refreshLocalNetworks(void) {
  QList<DiscoveryRanges::Net> found;
  for(const QNetworkInterface& ni : QNetworkInterface::allInterfaces()) {
    const auto f = ni.flags();
    if(!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning) || (f & QNetworkInterface::IsLoopBack))
      continue;
    for(const QNetworkAddressEntry& e : ni.addressEntries()) {
      if(e.ip().protocol() != QAbstractSocket::IPv4Protocol)
        continue;
      const quint32 a = e.ip().toIPv4Address(), m = e.netmask().toIPv4Address();
      if(!DiscoveryRanges::isPrivate(a) || a == ipAddress.toIPv4Address() ||
         (ipAddress.protocol() == QAbstractSocket::IPv4Protocol && subnetMask.protocol() == QAbstractSocket::IPv4Protocol &&
          (a & subnetMask.toIPv4Address()) == (ipAddress.toIPv4Address() & subnetMask.toIPv4Address())))
        continue;
      found.append({a, m});
    }
  }
  extraNets = found;
}

//  Windows: the routing table and the neighbour (ARP) table tell which other networks exist around us.
//  Read now and then, asynchronously; only the networks are used, nothing is stored.
void lmcUdpNetwork::refreshOsHints(void) {
#ifdef Q_OS_WIN
  const qint64 now = QDateTime::currentMSecsSinceEpoch();
  if(osHintsAt && now - osHintsAt < 10 * 60 * 1000)
    return;
  osHintsAt = now;
  auto run = [this](const QString& program, const QStringList& args, bool routes) {
    QProcess* p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p, routes]() {
      const QString out = QString::fromLocal8Bit(p->readAllStandardOutput());
      p->deleteLater();
      applyOsHints(out, routes);
    });
    connect(p, &QProcess::errorOccurred, this, [p](QProcess::ProcessError e) {
      if(e == QProcess::FailedToStart)
        p->deleteLater();
    });
    p->setProgram(program);
    p->setArguments(args);
    p->start();
  };
  run(QStringLiteral("route"), QStringList() << QStringLiteral("print") << QStringLiteral("-4"), true);
  run(QStringLiteral("arp"), QStringList() << QStringLiteral("-a"), false);
#endif
}

void lmcUdpNetwork::applyOsHints(const QString& output, bool routes) {
  if(routes) {
    for(const DiscoveryRanges::Net& n : DiscoveryRanges::parseRoutes(output)) {
      const quint32 last = (n.ip & n.mask) | ~n.mask;
      for(quint32 b = n.ip & n.mask & 0xFFFFFF00u; b <= (last & 0xFFFFFF00u) && b >= (n.ip & n.mask & 0xFFFFFF00u); b += 256)
        learnNet(b);
    }
  } else {
    for(quint32 a : DiscoveryRanges::parseArp(output))
      learnNet(a & 0xFFFFFF00u);
  }
}

//  Gossip: peers tell us which subnets they know; adopt the private ones so the next scan starts there.
void lmcUdpNetwork::learnSubnetList(const QString& csv) {
  for(const QString& s : csv.split(',', Qt::SkipEmptyParts)) {
    QHostAddress h(s.section('/', 0, 0));
    bool ok = false;
    quint32 a = h.toIPv4Address(&ok);
    if(ok)
      learnNet(a & 0xFFFFFF00u);
  }
}

QString lmcUdpNetwork::knownSubnetList(void) const {
  QStringList l;
  if(ipAddress.protocol() == QAbstractSocket::IPv4Protocol)
    l << QHostAddress(ipAddress.toIPv4Address() & 0xFFFFFF00u).toString();
  for(const DiscoveryRanges::Net& n : extraNets)
    l << QHostAddress(n.ip & n.mask & 0xFFFFFF00u).toString();
  for(quint32 n : learnedNets)
    l << QHostAddress(n).toString();
  return l.join(',');
}

void lmcUdpNetwork::learnNet(quint32 net) {
  const quint32 a = net;
  if(!DiscoveryRanges::isPrivate(a))
    return;
  if(ipAddress.protocol() == QAbstractSocket::IPv4Protocol && subnetMask.protocol() == QAbstractSocket::IPv4Protocol &&
     (a & subnetMask.toIPv4Address()) == (ipAddress.toIPv4Address() & subnetMask.toIPv4Address()))
    return;
  if(isLocalAddress(a) || learnedNets.contains(net) || learnedNets.size() >= 64)
    return;
  learnedNets << net;
  QStringList l;
  for(quint32 n : learnedNets)
    l << QHostAddress(n).toString();
  pSettings->setValue("Discovery/Learned", l.join(','));
  qCInfo(lmcNetUdp(), "Discovery: learned subnet %s/24", qPrintable(QHostAddress(net).toString()));
  if(!lastDatagram.isEmpty() && !scanTimer->isActive())
    startScan(false);
}

QStringList lmcUdpNetwork::learnedSubnets(void) const {
  QStringList l;
  for(quint32 n : learnedNets)
    l << QHostAddress(n).toString() + "/24";
  return l;
}

int lmcUdpNetwork::scanQueueSize(void) const {
  return scanPlan.size() - scanRange;
}

void lmcUdpNetwork::sendDatagram(QHostAddress remoteAddress, QByteArray& datagram) {
  if(!isRunning)
    return;

  qCDebug(lmcNetUdp(), "%s",
          qPrintable("Sending UDP datagram to " + remoteAddress.toString() + ":" + QString::number(nUdpPort)));
  pUdpSender->writeDatagram(datagram.data(), datagram.size(), remoteAddress, nUdpPort);
}

bool lmcUdpNetwork::startReceiving(void) {
  qCInfo(lmcNetUdp(), "%s", qPrintable("Binding UDP listener to port " + QString::number(nUdpPort)));

  if(pUdpReceiver->bind(QHostAddress::AnyIPv4, nUdpPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
    qCInfo(lmcNetUdp(), "Success");
    qCInfo(lmcNetUdp(), "%s",
           qPrintable("Joining multicast group " + multicastAddress.toString() +
                      " on interface " + multicastInterface.humanReadableName()));
    bool joined = pUdpReceiver->joinMulticastGroup(multicastAddress, multicastInterface);
    qCInfo(lmcNetUdp(), "%s", (joined ? "Success" : "Failed"));
    connect(pUdpReceiver, &QIODevice::readyRead, this, &lmcUdpNetwork::processPendingDatagrams);
    return true;
  }

  qCCritical(lmcNetUdp(), "Failed");
  return false;
}

void lmcUdpNetwork::parseDatagram(QString* lpszAddress, QByteArray& baDatagram) {
  qCDebug(lmcNetUdp(), "%s", qPrintable("UDP datagram received from " + *lpszAddress));
  DatagramHeader* pHeader = new DatagramHeader(DT_Broadcast, QString(), *lpszAddress);
  QString szData = QString::fromUtf8(baDatagram.data(), baDatagram.length());
  emit broadcastReceived(pHeader, &szData);
}

void lmcUdpNetwork::setDefaultBroadcast(void) {
  if(ipAddress.protocol() != QAbstractSocket::IPv4Protocol)
    return;

  //	The network broadcast address is obtained by ORing the host address and
  //	bit inversed subnet mask
  quint32 ipv4 = ipAddress.toIPv4Address();
  quint32 invMask = ~(subnetMask.toIPv4Address());
  defBroadcast = QHostAddress((ipv4 | invMask));
}
