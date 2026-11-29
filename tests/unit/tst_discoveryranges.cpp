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
