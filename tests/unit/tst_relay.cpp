// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include "core/crypto.h"
#include "messaging/relaystore.h"

class TstRelay : public QObject {
  Q_OBJECT
  lmcCrypto a, b, c;   // sender, recipient, carrier
  QByteArray pa, pb, pc;
  qint64 now = 1800000000000LL;
private slots:
  void initTestCase() {
    pa = a.generateRSA();
    pb = b.generateRSA();
    pc = c.generateRSA();
    QVERIFY(!pa.isEmpty() && !pb.isEmpty() && !pc.isEmpty());
  }
  void sealOpenAndSign() {
    const QByteArray plain = "hello \xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7";
    const QByteArray s = lmcCrypto::sealTo(pb, plain);
    QVERIFY(!s.isEmpty());
    QCOMPARE(b.openSealed(s), plain);
    QVERIFY(c.openSealed(s).isEmpty());          // carrier cannot read
    QByteArray t = s;
    t[t.size() - 1] = char(t[t.size() - 1] ^ 1);
    QVERIFY(b.openSealed(t).isEmpty());          // tampering detected (GCM tag)
    QVERIFY(b.openSealed(s.left(20)).isEmpty());
    const QByteArray sig = a.sign("data");
    QVERIFY(lmcCrypto::verify(pa, "data", sig));
    QVERIFY(!lmcCrypto::verify(pa, "dat4", sig));
    QVERIFY(!lmcCrypto::verify(pb, "data", sig));
    QVERIFY(lmcCrypto::sealTo(QByteArray("junk"), "x").isEmpty());
  }
  void envelopeRoundTrip() {
    const QByteArray blob = RelayEnvelope::build(a, pb, "A", "Alice", "B", now, 42, "<message/>");
    QVERIFY(!blob.isEmpty());
    RelayInner in;
    QString why;
    QVERIFY2(RelayEnvelope::open(b, blob, "B", now + 1000, RelayEnvelope::keyHash(pa), &in, &why), qPrintable(why));
    QCOMPARE(in.from, QString("A"));
    QCOMPARE(in.name, QString("Alice"));
    QCOMPARE(in.mid, qint64(42));
    QCOMPARE(in.payload, QByteArray("<message/>"));
  }
  void envelopeRejects() {
    const QByteArray blob = RelayEnvelope::build(a, pb, "A", "Alice", "B", now, 7, "x");
    RelayInner in;
    QString why;
    QVERIFY(!RelayEnvelope::open(b, blob, "OTHER", now, RelayEnvelope::keyHash(pa), &in, &why));
    QCOMPARE(why, QString("not for me"));
    QVERIFY(!RelayEnvelope::open(b, blob, "B", now, QString(), &in, &why));          // unknown sender
    QVERIFY(!RelayEnvelope::open(b, blob, "B", now, RelayEnvelope::keyHash(pc), &in, &why)); // other key
    QVERIFY(!RelayEnvelope::open(b, blob, "B", now + RelayEnvelope::kMaxAgeMs + 1, RelayEnvelope::keyHash(pa), &in, &why));
    QCOMPARE(why, QString("expired"));
    QVERIFY(!RelayEnvelope::open(b, blob, "B", now - RelayEnvelope::kMaxFutureMs - 1000, RelayEnvelope::keyHash(pa), &in, &why));
    // the carrier forges a message "from A" with its own key: rejected as untrusted key
    const QByteArray forged = RelayEnvelope::build(c, pb, "A", "Alice", "B", now, 9, "evil");
    QVERIFY(!RelayEnvelope::open(b, forged, "B", now, RelayEnvelope::keyHash(pa), &in, &why));
    QVERIFY(why.contains("trusted") || why.contains("signature"));
    QVERIFY(RelayEnvelope::build(a, pb, "A", "Alice", "B", now, 1, QByteArray(RelayEnvelope::kMaxPayload + 1, 'x')).isEmpty());
  }
  void storeLimitsAndTtl() {
    RelayStore st;
    QVERIFY(st.add("B", "blob1", now));
    QVERIFY(!st.add("B", "blob1", now));                 // duplicate
    QCOMPARE(st.count("B"), 1);
    for(int i = 0; i < RelayStore::kMaxPerRecipient - 1; i++)
      QVERIFY(st.add("B", QByteArray("b") + QByteArray::number(i), now));
    QVERIFY(!st.add("B", "overflow", now));              // per recipient cap
    QVERIFY(!st.add("B", QByteArray(RelayStore::kMaxBlob + 1, 'z'), now));
    st.remove("B", RelayStore::hashOf("blob1"));
    QCOMPARE(st.count("B"), RelayStore::kMaxPerRecipient - 1);
    QCOMPARE(st.pending("B", now).size(), RelayStore::kMaxPerRecipient - 1);
    QCOMPARE(st.pending("B", now + RelayStore::kTtlMs + 1).size(), 0);   // expired
    QCOMPARE(st.count(), 0);
    for(int r = 0; r < 10; r++)
      for(int i = 0; i < 25; i++)
        st.add(QString("R%1").arg(r), QByteArray::number(r * 100 + i), now);
    QVERIFY(st.count() <= RelayStore::kMaxTotal);        // total cap
  }
};
QTEST_MAIN(TstRelay)
#include "tst_relay.moc"
