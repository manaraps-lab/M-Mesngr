// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Quick polls (votes) and pinned announcements over the chat action model.
#include <QtTest>
#include "core/definitions.h"
#include "gui/chat/chatactions.h"
#include "gui/chat/chatmessagemodel.h"
#include "messaging/xmlmessage.h"

class TstPollPin : public QObject {
  Q_OBJECT
  static XmlMessage poll(const QString& mid, int n) {
    XmlMessage m;
    m.addHeader(XN_TIME, QString::number(QDateTime::currentMSecsSinceEpoch()));
    m.addData(XN_MID, mid);
    m.addData(XN_POLL, QString::number(n));
    m.addData(XN_MESSAGE, "Lunch?\n1) Pizza\n2) Rice");
    return m;
  }
private slots:
  void parsePoll() {
    QString q; QStringList o;
    QVERIFY(ChatActions::parsePoll("Q?\nA\n\nB\n", &q, &o));
    QCOMPARE(q, QString("Q?"));
    QCOMPARE(o, QStringList({"A", "B"}));
    QVERIFY(!ChatActions::parsePoll("Q?\nA", &q, &o));
    QVERIFY(!ChatActions::parsePoll("Q?\n1\n2\n3\n4\n5", &q, &o));
    QCOMPARE(ChatActions::pollBody("Q", {"a", "b"}), QString("Q\n1) a\n2) b"));
  }
  void votesToggleAndMove() {
    ChatActions::newMid();
    QString s = ChatActions::toggleReaction({}, "v0", "u1");
    s = ChatActions::toggleReaction(s, "v1", "u1"); // moves the vote
    QCOMPARE(s, QString("v1:u1"));
    s = ChatActions::toggleReaction(s, "v1", "u2");
    QCOMPARE(ChatActions::reactionCounts(s).first().second, 2);
    QCOMPARE(ChatActions::glyph("v1"), QString("#2"));
  }
  void modelVoteRules() {
    ChatMessageModel model;
    const QString mid = "0123456789abcdef";
    QString peer = "peer", name = "Peer";
    XmlMessage x = poll(mid, 2);
    model.appendMessageLog(MT_Message, &peer, &name, &x);
    QVERIFY(model.applyAction("vote", mid, "me", "v0"));
    QVERIFY(!model.applyAction("vote", mid, "me", "v2"));   // beyond option count
    QVERIFY(!model.applyAction("react", mid, "me", "v1"));  // react cannot carry poll keys
    QVERIFY(!model.applyAction("vote", mid, "me", "heart"));
    QVERIFY(!model.applyAction("edit", mid, "peer", "new")); // polls are not editable
    const QModelIndex i = model.index(0, 0);
    QCOMPARE(i.data(ChatMessageModel::PollRole).toInt(), 2);
    QVERIFY(i.data(ChatMessageModel::ReactionsRole).toString().contains("#1 1"));
  }
  void pinUnpinAndDelete() {
    ChatMessageModel model;
    const QString mid = "fedcba9876543210";
    QString peer = "peer", name = "Peer";
    XmlMessage x;
    x.addHeader(XN_TIME, QString::number(QDateTime::currentMSecsSinceEpoch()));
    x.addData(XN_MID, mid);
    x.addData(XN_MESSAGE, "Meeting at 10");
    model.appendMessageLog(MT_Message, &peer, &name, &x);
    QString m, t, n;
    QVERIFY(!model.lastPinned(&m, &t, &n));
    QVERIFY(model.applyAction("pin", mid, "me", "1"));       // anyone in the chat may pin
    QVERIFY(!model.applyAction("pin", mid, "me", "1"));      // no change
    QVERIFY(model.lastPinned(&m, &t, &n));
    QCOMPARE(m, mid);
    QVERIFY(t.contains("Meeting"));
    QVERIFY(!model.applyAction("pin", mid, "me", "x"));
    QVERIFY(model.applyAction("pin", mid, "peer", "0"));
    QVERIFY(!model.lastPinned(&m, &t, &n));
    QVERIFY(model.applyAction("pin", mid, "me", "1"));
    QVERIFY(model.applyAction("delete", mid, "peer", QString())); // author deletes
    QVERIFY(!model.lastPinned(&m, &t, &n));
  }
};
QTEST_MAIN(TstPollPin)
#include "tst_pollpin.moc"
