// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include "core/connectiondoctor.h"

using namespace ConnectionDoctor;

class TstConnectionDoctor : public QObject {
  Q_OBJECT
  static Facts base(const QString& peer) {
    Facts f;
    f.peer = QHostAddress(peer);
    f.localNets << qMakePair(QHostAddress(QStringLiteral("192.168.18.8")), 24);
    return f;
  }
private slots:
  void badAndSelf() {
    QCOMPARE(analyze(base("8.8.8.8")), QList<Finding>({BadAddress}));
    QCOMPARE(analyze(base("not an ip")), QList<Finding>({BadAddress}));
    QCOMPARE(analyze(base("192.168.18.8")), QList<Finding>({SameAddress}));
    Facts f = base("192.168.18.9");
    f.localNets.clear();
    QCOMPARE(analyze(f), QList<Finding>({NoNetwork}));
  }
  void subnets() {
    QVERIFY(analyze(base("192.168.18.40")).contains(SameSubnet));
    QVERIFY(analyze(base("192.168.20.5")).contains(OtherSubnet));
    QVERIFY(!analyze(base("192.168.20.5")).contains(SameSubnet));
    QVERIFY(isPrivateV4(QHostAddress("10.1.2.3")));
    QVERIFY(isPrivateV4(QHostAddress("172.16.0.9")));
    QVERIFY(!isPrivateV4(QHostAddress("172.32.0.1")));
    QVERIFY(!isPrivateV4(QHostAddress("::1")));
  }
  void tcpOutcomes() {
    Facts f = base("192.168.20.5");
    f.tcpTried = true;
    f.tcpConnected = true;
    QVERIFY(analyze(f).contains(Reachable));
    f.tcpConnected = false;
    f.tcpRefused = true;
    QVERIFY(analyze(f).contains(Refused));
    f.tcpRefused = false;
    const QList<Finding> t = analyze(f);
    QVERIFY(t.contains(TimedOut) && !t.contains(Reachable) && !t.contains(Refused));
  }
  void firewallAndListed() {
    Facts f = base("192.168.18.40");
    f.firewallChecked = true;
    f.firewallRulePresent = false;
    f.alreadyListed = true;
    const QList<Finding> r = analyze(f);
    QVERIFY(r.contains(FirewallRuleMissing) && r.contains(AlreadyListed));
    f.firewallRulePresent = true;
    QVERIFY(!analyze(f).contains(FirewallRuleMissing));
  }
};
QTEST_MAIN(TstConnectionDoctor)
#include "tst_connectiondoctor.moc"
