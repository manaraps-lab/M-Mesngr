// End to end: two real lmcTcpNetwork instances on loopback exchange messages;
// the compact form is used only once the receiver is marked as understanding it.
#include <QtTest>
#include "core/crypto.h"
#include "core/shared.h"
#include "network/tcpnetwork.h"
#include "messaging/messagecodec.h"
#include "messaging/xmlmessage.h"

class TstWireCompact : public QObject {
  Q_OBJECT
  lmcCrypto ca, cb;
  lmcTcpNetwork *a = nullptr, *b = nullptr;
  QString idA = "aaaa", idB = "bbbb";
  QStringList gotB;
private slots:
  void initTestCase() {
    ca.generateRSA();
    cb.generateRSA();
    a = new lmcTcpNetwork();
    b = new lmcTcpNetwork();
    a->setLocalId(&idA); b->setLocalId(&idB);
    a->setCrypto(&ca); b->setCrypto(&cb);
    a->init(0); b->init(0);
    a->start(); b->start();
    QVERIFY(a->serverPort() > 0 && b->serverPort() > 0);
    connect(b, &lmcTcpNetwork::messageReceived, this, [this](DatagramHeader*, QString* m) { gotB << *m; });
    QString addr = "127.0.0.1";
    a->addConnection(&idB, &addr, b->serverPort());
    QTRY_VERIFY_WITH_TIMEOUT(a->canSendTo(&idB), 6000);
  }
  void plainThenCompactBothArrive() {
    XmlMessage m;
    m.addHeader(XN_FROM, idA);
    m.addData(XN_MESSAGE, QString::fromUtf8("أهلاً <بكم> & مرحباً"));
    QString xml = m.toString();
    a->sendMessage(&idB, &xml);               // peer not marked: plain XML
    a->setPeerCompact(idB, true);
    a->sendMessage(&idB, &xml);               // compact on the wire
    QTRY_COMPARE_WITH_TIMEOUT(gotB.size(), 2, 5000);
    for(const QString& g : gotB) {
      XmlMessage back(g);
      QVERIFY(back.isValid());
      QCOMPARE(back.data(XN_MESSAGE), m.data(XN_MESSAGE));
    }
  }
  void cleanupTestCase() { a->stop(); b->stop(); }
};
QTEST_MAIN(TstWireCompact)
#include "tst_wirecompact.moc"
