// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Measures the real chat view with a long history. Numbers are printed (qInfo) and only
// guarded by generous ceilings so the test catches order-of-magnitude regressions.
#include <QtTest>
#include <QElapsedTimer>
#include <QScrollBar>
#include "core/definitions.h"
#include "gui/chat/chatmessageview.h"
#include "messaging/xmlmessage.h"

class TstChatBench : public QObject {
  Q_OBJECT
private slots:
  void longHistory() {
    const int N = qEnvironmentVariableIntValue("MANARA_BENCH_N") > 0 ? qEnvironmentVariableIntValue("MANARA_BENCH_N") : 5000;
    ChatMessageView view;
    view.localId = "me";
    view.peerId = "peer";
    view.peerName = "Peer";
    view.resize(520, 700);
    view.show();
    QString me = "me", meName = "Me", peer = "peer", peerName = "Peer";
    QElapsedTimer t;
    t.start();
    for(int i = 0; i < N; i++) {
      XmlMessage m;
      m.addHeader(XN_TIME, QString::number(QDateTime::currentMSecsSinceEpoch() + i));
      m.addData(XN_MID, QString("%1").arg(i, 16, 16, QLatin1Char('0')));
      m.addData(XN_MESSAGE, QString::fromUtf8("رسالة رقم %1 — message number %1 with some more text to wrap around the bubble").arg(i));
      view.appendMessageLog(MT_Message, (i % 2) ? &me : &peer, (i % 2) ? &meName : &peerName, &m);
    }
    const qint64 appendMs = t.elapsed();
    QCOMPARE(view.rowCount(), N);

    t.restart();
    QPixmap first = view.grab();
    const qint64 firstPaintMs = t.elapsed();

    QScrollBar* sb = view.verticalScrollBar();
    t.restart();
    const int steps = 200;
    for(int i = 0; i < steps; i++) {
      sb->setValue(sb->maximum() - (i * sb->maximum() / steps));
      QCoreApplication::processEvents();
      view.grab();
    }
    const qint64 scrollMs = t.elapsed();

    t.restart();
    QString m2 = "peer", n2 = "Peer";
    for(int i = 0; i < 50; i++) {
      XmlMessage m;
      m.addHeader(XN_TIME, QString::number(QDateTime::currentMSecsSinceEpoch()));
      m.addData(XN_MESSAGE, "new");
      view.appendMessageLog(MT_Message, &m2, &n2, &m);
    }
    const qint64 appendMoreMs = t.elapsed();

    qInfo().noquote() << QString("BENCH rows=%1 appendAll=%2ms (%3 us/msg) firstPaint=%4ms scroll200frames=%5ms (%6 ms/frame) append50AtEnd=%7ms")
                             .arg(N).arg(appendMs).arg(appendMs * 1000.0 / N, 0, 'f', 1).arg(firstPaintMs).arg(scrollMs)
                             .arg(scrollMs / double(steps), 0, 'f', 2).arg(appendMoreMs);
    QVERIFY2(appendMs < 60000, "appending history is far too slow");
    QVERIFY2(scrollMs / double(steps) < 250.0, "scrolling frame time is far too slow");
  }
};
QTEST_MAIN(TstChatBench)
#include "tst_chatbench.moc"
