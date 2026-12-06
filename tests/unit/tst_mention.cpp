// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include <QtTest>
#include "core/mention.h"

class TstMention : public QObject {
  Q_OBJECT
private slots:
  void exactNameMatches() {
    QVERIFY(Mention::mentions("hello @Ahmed please look", "Ahmed"));
    QVERIFY(Mention::mentions("@ahmed", "Ahmed"));
    QVERIFY(Mention::mentions("thanks @Ahmed.", "Ahmed"));
  }
  void longerNameDoesNotMatch() {
    QVERIFY(!Mention::mentions("@Alice", "Ali"));
    QVERIFY(!Mention::mentions("@Ali2", "Ali"));
  }
  void needsTheAtSign() {
    QVERIFY(!Mention::mentions("Ahmed is here", "Ahmed"));
    QVERIFY(!Mention::mentions("mail me at a@Ahmed", "Ahmed"));
  }
  void arabicNames() {
    QVERIFY(Mention::mentions(QString::fromUtf8("مرحبا @أحمد تعال"), QString::fromUtf8("أحمد")));
    QVERIFY(!Mention::mentions(QString::fromUtf8("@أحمدي"), QString::fromUtf8("أحمد")));
  }
  void namesWithSpecialCharactersAreEscaped() {
    QVERIFY(Mention::mentions("@a.b(c) hi", "a.b(c)"));
    QVERIFY(!Mention::mentions("@axb(c)", "a.b(c)"));
    QVERIFY(!Mention::mentions("@x", ""));
  }
};
QTEST_MAIN(TstMention)
#include "tst_mention.moc"
