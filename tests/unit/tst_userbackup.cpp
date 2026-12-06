// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include <QtTest>
#include "core/userbackup.h"

static void put(const QString& path, const QByteArray& data) {
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile f(path);
  QVERIFY(f.open(QIODevice::WriteOnly));
  f.write(data);
}
static QByteArray get(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<missing>");
}

class TstUserBackup : public QObject {
  Q_OBJECT
private slots:
  void backupStageRestoreRoundTrip() {
    QTemporaryDir root;
    const QString data = root.filePath("data"), ini = root.filePath("app.ini"), dest = root.filePath("dest"),
                  pending = root.filePath("pending");
    put(data + "/messenger.db", "history-v1");
    put(data + "/keys/id.pem", "key-v1");
    put(data + "/logs/lmc_1.log", "do-not-copy");
    put(ini, "name=Ahmed");
    QList<UserBackup::Source> src{{"settings", ini, false}, {"localdata", data, true}};
    QDir().mkpath(dest);
    QString out, err;
    QVERIFY2(UserBackup::create(src, dest, &out, &err), qPrintable(err));
    QVERIFY(UserBackup::isBackup(out));
    QVERIFY(!QFileInfo::exists(out + "/localdata/logs/lmc_1.log"));
    QCOMPARE(get(out + "/localdata/keys/id.pem"), QByteArray("key-v1"));

    // the data changes afterwards, then the backup is restored
    put(data + "/messenger.db", "history-v2");
    put(data + "/extra.txt", "new");
    put(ini, "name=Other");
    QVERIFY2(UserBackup::stage(out, pending, &err), qPrintable(err));
    QCOMPARE(get(data + "/messenger.db"), QByteArray("history-v2"));   // staging touches nothing
    QCOMPARE(UserBackup::applyPending(pending, src, &err), 2);
    QCOMPARE(get(data + "/messenger.db"), QByteArray("history-v1"));
    QCOMPARE(get(ini), QByteArray("name=Ahmed"));
    QVERIFY(!QFileInfo::exists(data + "/extra.txt"));
    QCOMPARE(get(data + ".before-restore/messenger.db"), QByteArray("history-v2"));   // the replaced data is kept
    QCOMPARE(get(ini + ".before-restore"), QByteArray("name=Other"));
    QVERIFY(!QFileInfo::exists(pending));
  }
  void aFolderThatIsNotABackupIsRefused() {
    QTemporaryDir root;
    put(root.filePath("x/file.txt"), "x");
    QString err;
    QVERIFY(!UserBackup::stage(root.filePath("x"), root.filePath("p"), &err));
    QVERIFY(!QFileInfo::exists(root.filePath("p")));
    QCOMPARE(UserBackup::applyPending(root.filePath("none"), {}, &err), 0);
  }
  void missingSourcesAreSkipped() {
    QTemporaryDir root;
    QString out, err;
    QVERIFY(UserBackup::create({{"localdata", root.filePath("absent"), true}}, root.path(), &out, &err));
    QVERIFY(UserBackup::isBackup(out));
  }
};
QTEST_MAIN(TstUserBackup)
#include "tst_userbackup.moc"
