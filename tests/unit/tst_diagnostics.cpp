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
    QVERIFY2(r.contains("refused"), qPrintable(r));
    st.remove(IDS_TCPPORT);
  }
};

QTEST_MAIN(TstDiagnostics)
#include "tst_diagnostics.moc"
