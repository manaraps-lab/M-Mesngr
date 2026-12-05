#include <QtTest>
#include <QTcpServer>
#include "core/diagnostics.h"

class TstDiagnostics : public QObject {
  Q_OBJECT
private slots:
  void reachabilityDistinguishesOpenClosedAndSilent() {
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    lmcSettings st;
    st.setValue(IDS_TCPPORT, QString::number(server.serverPort()));
    Diagnostics::seenPeers().clear();
    Diagnostics::seenPeers().insert(QStringLiteral("127.0.0.1"));
    QString r = Diagnostics::reachabilitySection();
    QVERIFY2(r.contains("127.0.0.1"), qPrintable(r));
    QVERIFY2(r.contains("connected"), qPrintable(r));
    QVERIFY2(r.contains("this device"), qPrintable(r));
    server.close();
    r = Diagnostics::reachabilitySection();
    // Linux reports a closed loopback port as "refused" at once; Windows keeps retrying
    // loopback SYNs for several seconds, so the probe may end as "timeout". Either way the
    // port must NOT be reported as open.
    QVERIFY2(!r.contains("connected"), qPrintable(r));
    QVERIFY2(r.contains("refused") || r.contains("timeout"), qPrintable(r));
    st.remove(IDS_TCPPORT);
  }
  void reportNeverContainsTheLockHash() {
    lmcSettings st;
    st.setValue("Security/AppLock", QStringLiteral("pbkdf2-sha256$150000$AABBCC$DDEEFF"));
    const QString r = Diagnostics::report();
    st.remove("Security/AppLock");
    QVERIFY2(!r.contains("DDEEFF") && !r.contains("pbkdf2"), "lock hash leaked into the report");
  }
};

QTEST_MAIN(TstDiagnostics)
#include "tst_diagnostics.moc"
