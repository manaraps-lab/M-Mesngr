#include <QtTest>
#include "gui/chat/chatactions.h"

using namespace ChatActions;

class TstChatActions : public QObject {
  Q_OBJECT
private slots:
  void midsAreUniqueAndValid() {
    const QString a = newMid(), b = newMid();
    QVERIFY(validMid(a) && validMid(b));
    QVERIFY(a != b);
    QVERIFY(!validMid("short"));
    QVERIFY(!validMid("ZZZZZZZZZZZZZZZZ"));
  }
  void toggleAddsRemovesAndMoves() {
    QString s;
    s = toggleReaction(s, "ok", "u1");
    QCOMPARE(s, QString("ok:u1"));
    s = toggleReaction(s, "ok", "u2");
    QCOMPARE(s, QString("ok:u1,u2"));
    s = toggleReaction(s, "heart", "u1");     // one reaction per user: moves
    QCOMPARE(s, QString("ok:u2;heart:u1"));
    s = toggleReaction(s, "heart", "u1");     // same key again removes
    QCOMPARE(s, QString("ok:u2"));
    QVERIFY(userReacted(s, "ok", "u2"));
    QVERIFY(!userReacted(s, "ok", "u1"));
  }
  void countsFollowKeyOrder() {
    QString s = toggleReaction(toggleReaction(toggleReaction("", "heart", "a"), "ok", "b"), "ok", "c");
    const auto c = reactionCounts(s);
    QCOMPARE(c.size(), 2);
    QCOMPARE(c[0].first, QString("ok"));
    QCOMPARE(c[0].second, 2);
    QCOMPARE(c[1].first, QString("heart"));
  }
  void invalidInputsAreIgnored() {
    QCOMPARE(toggleReaction("", "bogus", "u1"), QString());
    QCOMPARE(toggleReaction("ok:u1", "ok", "bad;id"), QString("ok:u1"));
    QCOMPARE(toggleReaction("ok:u1", "ok", ""), QString("ok:u1"));
    QVERIFY(reactionCounts("junk;;ok:;:x;bogus:u1").isEmpty());
  }
  void glyphsExist() {
    for(const QString& k : reactionKeys())
      QVERIFY(!glyph(k).isEmpty());
  }
  void snippetCollapsesAndElides() {
    QCOMPARE(snippet("a \n\n  b\tc"), QString("a b c"));
    const QString longText(500, QLatin1Char('x'));
    const QString s = snippet(longText);
    QCOMPARE(s.size(), kSnippetChars);
    QVERIFY(s.endsWith(QChar(0x2026)));
  }
};
QTEST_MAIN(TstChatActions)
#include "tst_chatactions.moc"
