// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include <QtTest>
#include "core/crashguard.h"

class TstCrashGuard : public QObject {
  Q_OBJECT
private slots:
  void firstRunIsClean_thenUncleanExitIsDetected() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    CrashGuard::install(dir.path());
    QVERIFY(!CrashGuard::previousRunEndedBadly());
    QVERIFY(QFile::exists(dir.filePath("running.marker")));
    // the program "died" here: the marker was never removed
    CrashGuard::install(dir.path());
    QVERIFY(CrashGuard::previousRunEndedBadly());
    CrashGuard::markCleanExit();
    QVERIFY(!QFile::exists(dir.filePath("running.marker")));
    CrashGuard::install(dir.path());
    QVERIFY(!CrashGuard::previousRunEndedBadly());
    CrashGuard::markCleanExit();
  }
  void crashNotesKeepOnlyTheLastLines() {
    QTemporaryDir dir;
    QFile f(dir.filePath("crash.log"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    for(int i = 0; i < 9; i++)
      f.write(QByteArray("CRASH code=0x") + QByteArray::number(i) + "\r\n");
    f.close();
    const QStringList l = CrashGuard::recentCrashNotes(dir.path(), 3);
    QCOMPARE(l.size(), 3);
    QVERIFY(l.last().endsWith("8"));
    QVERIFY(CrashGuard::recentCrashNotes(dir.filePath("none")).isEmpty());
  }
};
QTEST_MAIN(TstCrashGuard)
#include "tst_crashguard.moc"
