// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Group room: messages carry ids, actions go to every member with the thread id, and incoming actions apply.

#include <QtTest>

#include <QFrame>
#include <QPushButton>
#include <QTextEdit>

#include "core/definitions.h"
#include "core/shared.h"
#include "gui/chat/chatmessageview.h"
#include "gui/chat/chatroomwindow.h"
#include "messaging/xmlmessage.h"

namespace {
User makeUser(const QString& id, const QString& name) {
  return User(id, QStringLiteral("1.0"), QStringLiteral("127.0.0.1"), name, QStringLiteral("chat"),
              QStringLiteral("General"), 0, QString(), QString(), QString::number(UC_Compact | UC_File));
}
struct Out {
  MessageType type;
  QString to;
  XmlMessage msg;
};
}  // namespace

class TstRoomActions : public QObject {
  Q_OBJECT
private slots:
  void actionsFlowInGroupRoom() {
    User me = makeUser(QStringLiteral("me"), QStringLiteral("Me"));
    User a = makeUser(QStringLiteral("a"), QStringLiteral("Alice"));
    User b = makeUser(QStringLiteral("b"), QStringLiteral("Bob"));
    lmcChatRoomWindow room;
    room.init(&me, true, QStringLiteral("thread-1"));
    room.addUser(&a);
    room.addUser(&b);
    room.show();
    QVERIFY(QTest::qWaitForWindowExposed(&room, 5000));

    QVector<Out> sent;
    connect(&room, &lmcChatRoomWindow::messageSent, &room, [&](MessageType t, QString* to, XmlMessage* m) {
      if(t == MT_Action || t == MT_GroupMessage)
        sent.append({t, to ? *to : QString(), *m});
    });

    // 1) our own message carries an id and a reply link
    QTextEdit* input = room.findChild<QTextEdit*>(QStringLiteral("txtMessage"));
    QVERIFY(input);
    input->setPlainText(QStringLiteral("hello room"));
    QMetaObject::invokeMethod(&room, "btnSend_clicked");
    QVector<Out> msgs;
    for(Out& o : sent)
      if(o.type == MT_GroupMessage && o.to != QStringLiteral("me") && !o.msg.data(XN_MESSAGE).isEmpty())
        msgs.append(o);
    QCOMPARE(msgs.size(), 2);                       // one copy per member
    const QString myMid = msgs[0].msg.data(XN_MID);
    QVERIFY(!myMid.isEmpty());
    QCOMPARE(msgs[1].msg.data(XN_MID), myMid);   // same id for everybody

    // 2) a member's message arrives; we pin it -> an action goes to BOTH members with the thread
    XmlMessage in;
    in.addHeader(XN_TIME, QString::number(QDateTime::currentMSecsSinceEpoch()));
    in.addData(XN_MID, QStringLiteral("00aa11bb22cc33dd"));
    in.addData(XN_THREAD, QStringLiteral("thread-1"));
    in.addData(XN_GROUPMSGOP, GroupMsgOpNames[GMO_Message]);
    in.addData(XN_MESSAGE, QStringLiteral("meeting at five"));
    QString aId = QStringLiteral("a");
    room.receiveMessage(MT_GroupMessage, &aId, &in);

    sent.clear();
    QMetaObject::invokeMethod(&room, "onPinRequested", Q_ARG(QString, QStringLiteral("00aa11bb22cc33dd")), Q_ARG(bool, true));
    QCOMPARE(sent.size(), 2);
    QSet<QString> targets;
    for(Out& o : sent) {
      QCOMPARE(o.type, MT_Action);
      QCOMPARE(o.msg.data(XN_ACTION), QStringLiteral("pin"));
      QCOMPARE(o.msg.data(XN_TARGET), QStringLiteral("00aa11bb22cc33dd"));
      QCOMPARE(o.msg.data(XN_THREAD), QStringLiteral("thread-1"));
      targets.insert(o.to);
    }
    QCOMPARE(targets, QSet<QString>({QStringLiteral("a"), QStringLiteral("b")}));
    QFrame* pinBar = room.findChild<QFrame*>(QStringLiteral("pinnedBar"));
    QVERIFY(pinBar && pinBar->isVisible());

    // 3) the author edits her own message; somebody else cannot
    ChatMessageView* view = room.findChild<ChatMessageView*>();
    QVERIFY(view);
    auto action = [&](const QString& who, const QString& act, const QString& val) {
      XmlMessage x;
      x.addData(XN_ACTION, act);
      x.addData(XN_TARGET, QStringLiteral("00aa11bb22cc33dd"));
      x.addData(XN_VALUE, val);
      x.addData(XN_THREAD, QStringLiteral("thread-1"));
      QString id = who;
      room.receiveMessage(MT_Action, &id, &x);
    };
    action(QStringLiteral("b"), QStringLiteral("edit"), QStringLiteral("hacked"));
    QString text;
    QVERIFY(view->messageInfo(QStringLiteral("00aa11bb22cc33dd"), &text, nullptr));
    QCOMPARE(text, QStringLiteral("meeting at five"));
    action(QStringLiteral("a"), QStringLiteral("edit"), QStringLiteral("meeting at six"));
    QVERIFY(view->messageInfo(QStringLiteral("00aa11bb22cc33dd"), &text, nullptr));
    QCOMPARE(text, QStringLiteral("meeting at six"));

    // 4) unpin from the bar's cancel button / action: bar hides
    QMetaObject::invokeMethod(&room, "onPinRequested", Q_ARG(QString, QStringLiteral("00aa11bb22cc33dd")), Q_ARG(bool, false));
    QVERIFY(!pinBar->isVisible());
  }
};

QTEST_MAIN(TstRoomActions)
#include "tst_roomactions.moc"
