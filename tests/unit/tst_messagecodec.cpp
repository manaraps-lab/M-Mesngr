#include <QtTest>
#include <QRandomGenerator>

#include "messaging/messagecodec.h"
#include "messaging/xmlmessage.h"

class TstMessageCodec : public QObject {
  Q_OBJECT
private slots:
  void roundTripKeepsEveryField() {
    XmlMessage m;
    m.addHeader(XN_FROM, "u-1");
    m.addHeader(XN_TO, "u-2");
    m.addHeader(XN_TIME, "1764000000000");
    m.addData(XN_MESSAGE, QString::fromUtf8("مرحباً بكم <b>&amp;</b> \"ok\" 'x' \n سطر ثانٍ"));
    m.addData(XN_FONT, "Segoe UI");
    m.addData("empty", "");
    const QString xml = m.toString();
    const QByteArray packed = MessageCodec::encode(xml);
    QVERIFY(!packed.isEmpty());
    QVERIFY(MessageCodec::isCompact(packed));
    XmlMessage back(MessageCodec::decode(packed));
    QVERIFY(back.isValid());
    QCOMPARE(back.header(XN_FROM), QString("u-1"));
    QCOMPARE(back.header(XN_TO), QString("u-2"));
    QCOMPARE(back.header(XN_TIME), QString("1764000000000"));
    QCOMPARE(back.data(XN_MESSAGE), m.data(XN_MESSAGE));
    QCOMPARE(back.data(XN_FONT), QString("Segoe UI"));
    QVERIFY(back.dataExists("empty"));
  }
  void compactIsSmallerThanXml() {
    XmlMessage m;
    m.addHeader(XN_FROM, "0123456789abcdef");
    m.addHeader(XN_TO, "fedcba9876543210");
    m.addHeader(XN_TIME, "1764000000000");
    m.addData(XN_MESSAGE, "hi");
    QVERIFY(MessageCodec::encode(m.toString()).size() < m.toString().toUtf8().size());
  }
  void duplicateNamesAndOrderSurvive() {
    XmlMessage m;
    m.addData("a", "1");
    m.addData("a", "2");
    m.addData("b", "3");
    XmlMessage back(MessageCodec::decode(MessageCodec::encode(m.toString())));
    QCOMPARE(back.data("a"), QString("1"));
    QCOMPARE(back.data("b"), QString("3"));
  }
  void unsupportedShapesFallBackToXml() {
    QVERIFY(MessageCodec::encode("not xml at all").isEmpty());
    QVERIFY(MessageCodec::encode("<other><head/><body/></other>").isEmpty());
    QVERIFY(MessageCodec::encode("<lmcmessage><head/><body><x><y>1</y></x></body></lmcmessage>").isEmpty());
    QVERIFY(MessageCodec::encode("<lmcmessage><head/><body><x k=\"1\">v</x></body></lmcmessage>").isEmpty());
    QVERIFY(MessageCodec::encode("<lmcmessage><head/></lmcmessage>").isEmpty());
  }
  void malformedInputNeverDecodes() {
    XmlMessage m;
    m.addHeader(XN_FROM, "u");
    m.addData(XN_MESSAGE, "hello world");
    const QByteArray good = MessageCodec::encode(m.toString());
    QVERIFY(!MessageCodec::decode(good).isEmpty());
    // every truncation is rejected
    for(int n = 0; n < good.size(); ++n)
      QVERIFY2(MessageCodec::decode(good.left(n)).isEmpty(), qPrintable(QString::number(n)));
    // trailing garbage is rejected
    QVERIFY(MessageCodec::decode(good + "x").isEmpty());
    // unknown version is rejected
    QByteArray v2 = good;
    v2[1] = 2;
    QVERIFY(MessageCodec::decode(v2).isEmpty());
    // a huge declared length is rejected without allocating it
    QByteArray huge;
    huge.append(char(0xB1));
    huge.append(char(1));
    huge.append(char(0)); huge.append(char(1));            // one head field
    huge.append(char(1)); huge.append('k');               // key "k"
    huge.append(char(0x7F)); huge.append(char(0xFF)); huge.append(char(0xFF)); huge.append(char(0xFF));
    QVERIFY(MessageCodec::decode(huge).isEmpty());
    // a key that is not a valid XML name
    XmlMessage bad;
    QByteArray evil = good;
    const int pos = evil.indexOf("from");
    QVERIFY(pos > 0);
    evil[pos] = '<';
    QVERIFY(MessageCodec::decode(evil).isEmpty());
  }
  void randomBytesNeverCrash() {
    QRandomGenerator rng(12345);
    for(int i = 0; i < 20000; ++i) {
      QByteArray b;
      b.append(char(0xB1));
      b.append(char(1));
      const int n = rng.bounded(64);
      for(int j = 0; j < n; ++j)
        b.append(char(rng.bounded(256)));
      (void)MessageCodec::decode(b);
    }
  }
  void plainXmlIsNotCompact() {
    XmlMessage m;
    QVERIFY(!MessageCodec::isCompact(m.toString().toUtf8()));
  }
};

QTEST_MAIN(TstMessageCodec)
#include "tst_messagecodec.moc"
