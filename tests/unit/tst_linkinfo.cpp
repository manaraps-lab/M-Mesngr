// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include "core/linkinfo.h"

class TstLinkInfo : public QObject {
  Q_OBJECT
private slots:
  void quality() {
    QCOMPARE(LinkInfo::qualityLevel(-1), 0);
    QCOMPARE(LinkInfo::qualityLevel(0), 4);
    QCOMPARE(LinkInfo::qualityLevel(20), 4);
    QCOMPARE(LinkInfo::qualityLevel(21), 3);
    QCOMPARE(LinkInfo::qualityLevel(60), 3);
    QCOMPARE(LinkInfo::qualityLevel(150), 2);
    QCOMPARE(LinkInfo::qualityLevel(151), 1);
    QCOMPARE(LinkInfo::qualityLevel(5000), 1);
  }
  void smoothing() {
    QCOMPARE(LinkInfo::smoothRtt(-1, 40), 40);
    QCOMPARE(LinkInfo::smoothRtt(40, 80), 50);
    QCOMPARE(LinkInfo::smoothRtt(40, -1), 40);
  }
  void parse() {
    QCOMPARE(LinkInfo::parseNetType("1"), 1);
    QCOMPARE(LinkInfo::parseNetType("2"), 2);
    QCOMPARE(LinkInfo::parseNetType("3"), 0);
    QCOMPARE(LinkInfo::parseNetType("x"), 0);
    QCOMPARE(LinkInfo::parseNetType(QString()), 0);
  }
  void unknownAddress() {
    QCOMPARE(LinkInfo::localNetType("not-an-ip"), 0);
    QCOMPARE(LinkInfo::localNetType("203.0.113.77"), 0);
  }
};
QTEST_APPLESS_MAIN(TstLinkInfo)
#include "tst_linkinfo.moc"
