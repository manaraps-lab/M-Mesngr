#include <QtTest>
#include "core/discoveryranges.h"

class TstDiscoveryRanges : public QObject {
  Q_OBJECT
private slots:
  void slash24() {
    auto l = DiscoveryRanges::expand({"192.168.10.0/24"});
    QCOMPARE(l.size(), 254);
    QCOMPARE(l.first().toString(), QString("192.168.10.1"));
    QCOMPARE(l.last().toString(), QString("192.168.10.254"));
  }
  void unalignedBaseIsMasked() {
    auto l = DiscoveryRanges::expand({"10.0.5.77/25"});
    QCOMPARE(l.size(), 126);
    QCOMPARE(l.first().toString(), QString("10.0.5.1"));
    QCOMPARE(l.last().toString(), QString("10.0.5.126"));
  }
  void singleHostAndDuplicates() {
    auto l = DiscoveryRanges::expand({"192.168.20.7", "192.168.20.7", "192.168.20.0/30"});
    QCOMPARE(l.size(), 3);  // .7, .1, .2
  }
  void badEntriesAreSkipped() {
    auto l = DiscoveryRanges::expand({"", "# comment", "abc", "10.0.0.0/8", "10.0.0.0/33", "1.2.3/24", "::1"});
    QVERIFY(l.isEmpty());
  }
  void totalIsCapped() {
    auto l = DiscoveryRanges::expand({"10.1.0.0/22", "10.2.0.0/22", "10.3.0.0/22"}, 2048, 1022);
    QCOMPARE(l.size(), 2048);
  }
  void autoOwnSubnetFirst() {
    auto r = DiscoveryRanges::autoRanges(0xC0A80A05u, 0xFFFFFF00u, {}, false);
    QCOMPARE(r.first().first, quint32(0xC0A80A01u));
    QCOMPARE(r.first().last, quint32(0xC0A80AFEu));
    QCOMPARE(r.first().tier, 1);
    int own = 0;
    for(auto& x : r) if(x.first == 0xC0A80A01u) own++;
    QCOMPARE(own, 1);  // no duplicate of own /24 in the common list
  }
  void autoLearnedBeforeCommon() {
    auto r = DiscoveryRanges::autoRanges(0xC0A80A05u, 0xFFFFFF00u, {0xAC100500u}, false);
    QCOMPARE(r.value(1).tier, 2);
    QCOMPARE(r.value(1).first, quint32(0xAC100501u));
  }
  void autoWideCoversPrivateBlocks() {
    auto r = DiscoveryRanges::autoRanges(0x0A050105u, 0xFFFFFF00u, {}, true);
    bool a = false, b = false, c = false;
    for(auto& x : r) {
      if(x.first == 0xC0A8C801u) a = true;   // 192.168.200.x
      if(x.first == 0x0A056301u) b = true;   // own 10.5.99.x (own /16)
      if(x.first == 0xAC100901u) c = true;   // 172.16.9.x
    }
    QVERIFY(a && b && c);
  }
  void autoSkipsPublicAndNoIp() {
    auto r = DiscoveryRanges::autoRanges(0x08080808u, 0xFFFFFF00u, {0x08080800u}, false);
    for(auto& x : r) QVERIFY(x.tier == 3);
    auto r2 = DiscoveryRanges::autoRanges(0, 0, {}, false);
    QVERIFY(!r2.isEmpty());
  }
  void autoLargeMaskUsesSlash24() {
    auto r = DiscoveryRanges::autoRanges(0x0A010305u, 0xFFFF0000u, {}, false);
    QCOMPARE(r.first().first, quint32(0x0A010301u));
    QCOMPARE(r.first().last, quint32(0x0A0103FEu));
  }
  void readsFile() {
    QTemporaryFile f;
    QVERIFY(f.open());
    f.write("# my networks\n192.168.1.0/24  # main\n\n10.0.5.0/24\n");
    f.flush();
    QStringList s = DiscoveryRanges::readFile(f.fileName());
    QCOMPARE(s, QStringList({"192.168.1.0/24", "10.0.5.0/24"}));
  }
};
QTEST_MAIN(TstDiscoveryRanges)
#include "tst_discoveryranges.moc"
