#include <QtTest>
#include "core/definitions.h"
#include "gui/chat/chatactions.h"
#include "gui/chat/chatmessagemodel.h"
#include "messaging/xmlmessage.h"

namespace {
XmlMessage msg(const QString& text, const QString& mid, const QString& replyTo = QString()) {
  XmlMessage m;
  m.addHeader(XN_TIME, QString::number(QDateTime::currentMSecsSinceEpoch()));
  m.addData(XN_MESSAGE, text);
  m.addData(XN_MID, mid);
  if(!replyTo.isEmpty()) {
    m.addData(XN_REPLYTO, replyTo);
    m.addData(XN_REPLYNAME, "Sara");
    m.addData(XN_REPLYTEXT, "the quoted words");
  }
  return m;
}
}  // namespace

class TstChatActionModel : public QObject {
  Q_OBJECT
  QString mid1 = ChatActions::newMid(), mid2 = ChatActions::newMid();
  QString me = "me", sara = "sara", name = "Sara";
  ChatMessageModel model;
  void load() {
    model.clearLog();
    model.localId = me;
    XmlMessage a = msg("first", mid1), b = msg("second", mid2, mid1);
    model.appendMessageLog(MT_Message, &sara, &name, &a);
    QString myName = "Me";
    model.appendMessageLog(MT_Message, &me, &myName, &b);
  }
private slots:
  void midAndReplyRoles() {
    load();
    QCOMPARE(model.rowForMid(mid1), 0);
    QCOMPARE(model.index(1, 0).data(ChatMessageModel::MidRole).toString(), mid2);
    QCOMPARE(model.index(1, 0).data(ChatMessageModel::ReplyRole).toString(), QString("Sara\nthe quoted words"));
    QVERIFY(!model.index(0, 0).data(ChatMessageModel::ReplyRole).isValid());
    QCOMPARE(model.rowForMid("ffffffffffffffff"), -1);
  }
  void reactionsToggleAndShow() {
    load();
    QVERIFY(model.applyAction("react", mid1, "bob", "ok"));
    QVERIFY(model.applyAction("react", mid1, me, "ok"));
    QCOMPARE(model.index(0, 0).data(ChatMessageModel::ReactionsRole).toString(),
             ChatActions::glyph("ok") + " 2");
    QVERIFY(model.applyAction("react", mid1, me, "ok"));            // toggles off
    QCOMPARE(model.index(0, 0).data(ChatMessageModel::ReactionsRole).toString(),
             ChatActions::glyph("ok") + " 1");
    QVERIFY(!model.applyAction("react", mid1, me, "bogus"));
  }
  void onlyTheAuthorEditsAndDeletes() {
    load();
    // row 0 was written by sara
    QVERIFY(!model.applyAction("edit", mid1, "bob", "hacked"));
    QVERIFY(!model.applyAction("delete", mid1, me, QString()));
    QCOMPARE(model.index(0, 0).data(ChatMessageModel::TextRole).toString(), QString("first"));
    QVERIFY(model.applyAction("edit", mid1, sara, "first, fixed"));
    QCOMPARE(model.index(0, 0).data(ChatMessageModel::TextRole).toString(), QString("first, fixed"));
    QVERIFY(model.index(0, 0).data(ChatMessageModel::EditedRole).toBool());
    QVERIFY(!model.applyAction("edit", mid1, sara, QString()));       // empty edit refused
    QVERIFY(!model.applyAction("edit", mid1, sara, QString(ChatActions::kMaxEditChars + 1, 'x')));
  }
  void deleteReplacesTextAndBlocksFurtherChanges() {
    load();
    QVERIFY(model.applyAction("react", mid1, me, "heart"));
    QVERIFY(model.applyAction("delete", mid1, sara, QString()));
    QVERIFY(model.index(0, 0).data(ChatMessageModel::DeletedRole).toBool());
    QVERIFY(!model.index(0, 0).data(ChatMessageModel::ReactionsRole).isValid());
    QVERIFY(model.index(0, 0).data(ChatMessageModel::TextRole).toString() != QString("first"));
    QVERIFY(!model.applyAction("edit", mid1, sara, "back"));
    QVERIFY(!model.applyAction("react", mid1, me, "ok"));
    QVERIFY(!model.applyAction("delete", mid1, sara, QString()));
  }
  void unknownActionOrMidIsIgnored() {
    load();
    QVERIFY(!model.applyAction("explode", mid1, sara, QString()));
    QVERIFY(!model.applyAction("react", "0000000000000000", me, "ok"));
    QVERIFY(!model.applyAction("react", "not-a-mid", me, "ok"));
  }
  void changesSurviveHistorySaveRestore() {
    load();
    model.applyAction("react", mid1, me, "heart");
    model.applyAction("edit", mid1, sara, "edited text");
    ChatMessageModel restored;
    restored.setMessages(model.messages());
    QCOMPARE(restored.index(0, 0).data(ChatMessageModel::TextRole).toString(), QString("edited text"));
    QVERIFY(restored.index(0, 0).data(ChatMessageModel::EditedRole).toBool());
    QVERIFY(restored.index(0, 0).data(ChatMessageModel::ReactionsRole).isValid());
  }
};
QTEST_MAIN(TstChatActionModel)
#include "tst_chatactionmodel.moc"
