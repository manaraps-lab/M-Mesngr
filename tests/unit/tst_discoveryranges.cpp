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

  void otherAdaptersAreScannedAsOwnSubnets() {
    // cable 192.168.18.x/24 primary, Wi-Fi 10.20.30.7/24 secondary
    auto r = DiscoveryRanges::autoRanges(0xC0A81205u, 0xFFFFFF00u, {}, false, {{0x0A141E07u, 0xFFFFFF00u}});
    int tier1 = 0;
    bool wifi = false;
    for(const auto& x : r)
      if(x.tier == 1) {
        tier1++;
        wifi = wifi || (x.first == 0x0A141E01u && x.last == 0x0A141EFEu);
      }
    QCOMPARE(tier1, 2);
    QVERIFY(wifi);
    // a public secondary address is ignored
    auto r2 = DiscoveryRanges::autoRanges(0xC0A81205u, 0xFFFFFF00u, {}, false, {{0x08080808u, 0xFFFFFF00u}});
    int t1 = 0;
    for(const auto& x : r2)
      t1 += x.tier == 1;
    QCOMPARE(t1, 1);
  }
  void routePrintGivesPrivateNetworksAndTheGateway() {
    const QString text =
      "IPv4 Route Table\n"
      "===========================================================================\n"
      "Active Routes:\n"
      "Network Destination        Netmask          Gateway       Interface  Metric\n"
      "          0.0.0.0          0.0.0.0     192.168.18.1   192.168.18.55     25\n"
      "        127.0.0.0        255.0.0.0         On-link         127.0.0.1    331\n"
      "     192.168.18.0    255.255.255.0         On-link     192.168.18.55    281\n"
      "    192.168.18.55  255.255.255.255         On-link     192.168.18.55    281\n"
      "      192.168.40.0    255.255.255.0     192.168.18.2   192.168.18.55     26\n"
      "         10.5.0.0      255.255.0.0     192.168.18.3   192.168.18.55     26\n"
      "      224.0.0.0        240.0.0.0         On-link     192.168.18.55    281\n"
      "      8.8.8.0         255.255.255.0     192.168.18.1   192.168.18.55     26\n"
      "      10.9.9.0        255.0.255.0       192.168.18.1   192.168.18.55     26\n";
    quint32 gw = 0;
    const auto nets = DiscoveryRanges::parseRoutes(text, &gw);
    QCOMPARE(gw, 0xC0A81201u);
    QList<quint32> got;
    for(const auto& n : nets)
      got << n.ip;
    QVERIFY(got.contains(0xC0A81200u));   // 192.168.18.0/24 (on-link rows count too)
    QVERIFY(got.contains(0xC0A82800u));   // 192.168.40.0/24 behind another router
    QVERIFY(!got.contains(0x0A050000u));  // /16 is left to the wide scan
    QVERIFY(!got.contains(0x08080800u));  // public
    QVERIFY(!got.contains(0x7F000000u));  // loopback
    QVERIFY(!got.contains(0x0A090900u));  // non-contiguous mask
    QCOMPARE(nets.size(), 2);
  }
  void arpGivesPrivateUnicastNeighboursOnly() {
    const QString text =
      "Interface: 192.168.18.55 --- 0x7\n"
      "  Internet Address      Physical Address      Type\n"
      "  192.168.18.1          aa-bb-cc-dd-ee-01     dynamic\n"
      "  192.168.18.77         aa-bb-cc-dd-ee-02     dynamic\n"
      "  192.168.18.255        ff-ff-ff-ff-ff-ff     static\n"
      "  224.0.0.22            01-00-5e-00-00-16     static\n"
      "  239.255.255.250       01-00-5e-7f-ff-fa     static\n"
      "  8.8.4.4               aa-bb-cc-dd-ee-09     dynamic\n";
    const auto n = DiscoveryRanges::parseArp(text);
    QCOMPARE(n.size(), 2);
    QVERIFY(n.contains(0xC0A8124Du));
  }
};
QTEST_MAIN(TstDiscoveryRanges)
#include "tst_discoveryranges.moc"
