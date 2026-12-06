// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QList>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QSet>
#include <QHash>
#include "core/discoveryranges.h"

struct DatagramHeader;
class lmcSettings;
class lmcCrypto;
class QUdpSocket;
class QTimer;
class QNetworkAddressEntry;

class lmcUdpNetwork : public QObject {
  Q_OBJECT

public:
  lmcUdpNetwork(void);
  ~lmcUdpNetwork(void);

  void init(int nPort = 0);
  void start(void);
  void suspend(void);
  void stop(void);
  void setLocalId(QString* lpszLocalId);
  void setCrypto(lmcCrypto* pCrypto);
  void sendBroadcast(QString* lpszData);
  void settingsChanged(void);
  void setMulticastInterface(const QNetworkInterface& networkInterface);
  void setIPAddress(const QString& szAddress, const QString& szSubnet);

  QStringList learnedSubnets(void) const;
  void learnSubnetList(const QString& csv);
  bool addDirectTarget(const QHostAddress& address);   // runtime: probe this host from now on
  QString knownSubnetList(void) const;
  int scanQueueSize(void) const;

  bool isConnected;
  bool canReceive;

signals:
  void broadcastReceived(DatagramHeader* pHeader, QString* lpszData);
  void connectionStateChanged(void);

private slots:
  void processPendingDatagrams(void);
  void processSenderDatagrams(void);
  void scanTick(void);
  void rescan(void);

private:
  void sendDatagram(QHostAddress remoteAddress, QByteArray& baDatagram);
  bool startReceiving(void);
  void parseDatagram(QString* lpszAddress, QByteArray& baDatagram);
  void setDefaultBroadcast(void);
  void addDiscoveryTargets(void);
  void startScan(bool wide);
  void learnSender(const QHostAddress& from);
  void learnNet(quint32 net);
  void drain(QUdpSocket* socket, bool replyToSource);
  void refreshLocalNetworks(void);
  void publishNotes(bool wide);
  void refreshOsHints(void);
  void applyOsHints(const QString& output, bool routes);
  void rememberPeer(quint32 address);
  bool isLocalAddress(quint32 address) const;

  lmcSettings* pSettings;
  QUdpSocket* pUdpReceiver;
  QUdpSocket* pUdpSender;
  lmcCrypto* pCrypto;

  bool isRunning;
  quint16 nUdpPort;
  QHostAddress multicastAddress;
  QString localId;
  QNetworkInterface multicastInterface;
  QHostAddress ipAddress;
  QHostAddress subnetMask;
  QList<QHostAddress> broadcastList;
  QHostAddress defBroadcast;

  //  zero-configuration scan of private ranges (unicast, throttled)
  QTimer* scanTimer;
  QTimer* rescanTimer;
  QByteArray lastDatagram;
  QList<DiscoveryRanges::Range> scanPlan;
  int scanRange;
  quint32 scanNext;
  int rescanCount;
  QList<quint32> learnedNets;
  QList<DiscoveryRanges::Net> extraNets;   //  the computer'"'"'s other adapters (cable AND Wi-Fi at once)
  QSet<quint32> knownPeers;                 //  peers seen outside our subnets, kept across runs
  qint64 osHintsAt = 0;
  QHash<quint32, qint64> lastReply;  //  rate limit of replies to unknown sources
};
