// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include "core/safetycode.h"

class TstSafetyCode : public QObject {
  Q_OBJECT
private slots:
  void sameOnBothSides() {
    const QByteArray a("-----KEY A-----"), b("-----KEY B-----");
    const QString ab = SafetyCode::compute(a, b), ba = SafetyCode::compute(b, a);
    QCOMPARE(ab, ba);
    QVERIFY(QRegularExpression("^\\d{4}( \\d{4}){4}$").match(ab).hasMatch());
  }
  void changesWithAnyKey() {
    const QByteArray a("A"), b("B"), c("C");
    QVERIFY(SafetyCode::compute(a, b) != SafetyCode::compute(a, c));
    QVERIFY(SafetyCode::compute(a, b) != SafetyCode::compute(c, b));
  }
  void emptyKeyGivesNoCode() {
    QVERIFY(SafetyCode::compute(QByteArray(), QByteArray("x")).isEmpty());
    QVERIFY(SafetyCode::compute(QByteArray("x"), QByteArray()).isEmpty());
  }
};
QTEST_MAIN(TstSafetyCode)
#include "tst_safetycode.moc"
