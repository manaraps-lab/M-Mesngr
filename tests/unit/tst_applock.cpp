// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include "core/applock.h"

class TstAppLock : public QObject {
  Q_OBJECT
private slots:
  void rightAndWrongPassword() {
    const QString r = AppLock::makeRecord(QString::fromUtf8("كلمة سر 123"), 2000);
    QVERIFY(AppLock::verify(QString::fromUtf8("كلمة سر 123"), r));
    QVERIFY(!AppLock::verify(QStringLiteral("wrong"), r));
    QVERIFY(!AppLock::verify(QString(), r));
  }
  void recordHidesPasswordAndIsSalted() {
    const QString a = AppLock::makeRecord(QStringLiteral("secret"), 2000), b = AppLock::makeRecord(QStringLiteral("secret"), 2000);
    QVERIFY(!a.contains("secret"));
    QVERIFY(a != b);   // different salt each time
  }
  void garbageRecordsNeverVerify() {
    for(const QString& r : {QString(), QStringLiteral("x"), QStringLiteral("pbkdf2-sha256$10$aa$bb"),
                            QStringLiteral("md5$2000$aa$bb"), QStringLiteral("pbkdf2-sha256$2000$$")})
      QVERIFY(!AppLock::verify(QStringLiteral("x"), r));
  }
};
QTEST_MAIN(TstAppLock)
#include "tst_applock.moc"
