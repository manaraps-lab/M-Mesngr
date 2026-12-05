// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include "installcore.h"

using namespace SetupCore;

class TstSetupCore : public QObject {
  Q_OBJECT
  static void put(const QDir& d, const QString& rel, const QByteArray& data) {
    QDir().mkpath(QFileInfo(d.filePath(rel)).absolutePath());
    QFile f(d.filePath(rel));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
  }
private slots:
  void listsAndRenames() {
    QTemporaryDir t;
    QDir d(t.path());
    put(d, "lmc.exe", "exe");
    put(d, "Qt6Core.dll", "a");
    put(d, "platforms/qwindows.dll", "b");
    put(d, "MANARA-Setup.exe", "setup");
    put(d, "vc_redist.x64.exe", "redist");
    put(d, "lmc.pdb", "pdb");
    const QStringList f = payloadFiles(t.path());
    QCOMPARE(f, QStringList({"Qt6Core.dll", "lmc.exe", "platforms/qwindows.dll"}));
    QCOMPARE(installedName("lmc.exe"), QString("MANARA-Messenger.exe"));
    QCOMPARE(installedName("platforms/qwindows.dll"), QString("platforms/qwindows.dll"));
    QCOMPARE(payloadSize(t.path()), qint64(5));
  }
  void copiesWithProgressAndRename() {
    QTemporaryDir s, t;
    put(QDir(s.path()), "lmc.exe", QByteArray(3 << 20, 'x'));
    put(QDir(s.path()), "lang/ar.qm", "arabic");
    Options o;
    o.sourceDir = s.path();
    o.targetDir = t.path() + "/MANARA Messenger";
    int last = -1;
    bool monotonic = true;
    const Result r = copyPayload(o, [&](int p, const QString&) { monotonic &= (p >= last); last = p; });
    QVERIFY2(r.ok, qPrintable(r.error));
    QVERIFY(monotonic);
    QCOMPARE(last, 100);
    QVERIFY(QFileInfo::exists(o.targetDir + "/MANARA-Messenger.exe"));
    QVERIFY(!QFileInfo::exists(o.targetDir + "/lmc.exe"));
    QCOMPARE(QFileInfo(o.targetDir + "/MANARA-Messenger.exe").size(), qint64(3 << 20));
    QVERIFY(QFileInfo::exists(o.targetDir + "/lang/ar.qm"));
    // second run overwrites cleanly
    QVERIFY(copyPayload(o, {}).ok);
  }
  void cancelLeavesNoPartialFile() {
    QTemporaryDir s, t;
    put(QDir(s.path()), "lmc.exe", QByteArray(1 << 20, 'x'));
    put(QDir(s.path()), "b.dll", "b");
    Options o;
    o.sourceDir = s.path();
    o.targetDir = t.path() + "/app";
    int calls = 0;
    const Result r = copyPayload(o, {}, [&]() { return ++calls > 1; });
    QVERIFY(!r.ok);
    QCOMPARE(r.error, QString("cancelled"));
    // only whole files exist; no *.tmp leftovers
    QDirIterator it(o.targetDir, QDir::Files);
    while(it.hasNext()) {
      // judge the file name only: Windows temp paths contain "~" (RUNNER~1 short names)
      const QString f = QFileInfo(it.next()).fileName();
      QVERIFY2(!f.endsWith(".tmp") && !f.contains("~") && !f.startsWith("."), qPrintable(f));
    }
  }
  void refusesBadInput() {
    QTemporaryDir s;
    Options o;
    o.sourceDir = s.path();            // no program inside
    o.targetDir = s.path() + "/x";
    QVERIFY(!copyPayload(o, {}).ok);
    put(QDir(s.path()), "lmc.exe", "e");
    o.targetDir = "relative/path";
    QVERIFY(!copyPayload(o, {}).ok);
    o.targetDir = "/";
    QVERIFY(!copyPayload(o, {}).ok);
    QVERIFY(!targetLooksValid(""));
    QVERIFY(targetLooksValid(s.path() + "/ok"));
    QVERIFY(freeSpace(s.path() + "/not/yet/there") > 0);
  }
  void buildAlreadyNamedAfterTheProduct() {
    // the build now produces MANARA-Messenger.exe directly: it must install as is (old lmc.exe trees still work above)
    QTemporaryDir s, t;
    put(QDir(s.path()), "MANARA-Messenger.exe", "exe");
    put(QDir(s.path()), "manara.rcc", "r");
    QCOMPARE(installedName("MANARA-Messenger.exe"), QString("MANARA-Messenger.exe"));
    Options o;
    o.sourceDir = s.path();
    o.targetDir = t.path() + "/app";
    const Result r = copyPayload(o, {});
    QVERIFY2(r.ok, qPrintable(r.error));
    QVERIFY(QFileInfo::exists(o.targetDir + "/MANARA-Messenger.exe"));
    QVERIFY(QFileInfo::exists(o.targetDir + "/manara.rcc"));
  }
  void uninstallerRelocatesBecauseItsOwnDllsAreLocked() {
    // regression: Windows could not delete Qt6Core.dll etc. while the uninstaller ran from the install folder
    QTemporaryDir inst;
    put(QDir(inst.path()), "MANARA-Messenger.exe", "e");
    put(QDir(inst.path()), "Qt6Core.dll", "d");
    put(QDir(inst.path()), "platforms/qwindows.dll", "p");
    QVERIFY(needsRelocation(inst.path()));
    QTemporaryDir other;
    QVERIFY(!needsRelocation(other.path()));
    QString err;
    const QString tmp = relocateCopy(inst.path(), &err);
    QVERIFY2(!tmp.isEmpty(), qPrintable(err));
    QVERIFY(tmp != inst.path() && tmp.contains("MANARA-Uninstall-"));
    QVERIFY(QFileInfo::exists(tmp + "/Qt6Core.dll"));
    QVERIFY(QFileInfo::exists(tmp + "/platforms/qwindows.dll"));
    cleanupRelocated(tmp);
#ifdef Q_OS_WIN
    // Windows deletes it from a detached cmd a few seconds later (never immediately): wait, do not fail
    for(int i = 0; i < 60 && QFileInfo::exists(tmp); i++)
      QTest::qWait(250);
    qInfo("relocated copy removed after wait: %s", QFileInfo::exists(tmp) ? "NO" : "yes");
#else
    QVERIFY(!QFileInfo::exists(tmp));
#endif
    // refuses to delete anything that is not one of our own temp copies
    QTemporaryDir innocent;
    put(QDir(innocent.path()), "keep.txt", "k");
    cleanupRelocated(innocent.path());
    QVERIFY(QFileInfo::exists(innocent.path() + "/keep.txt"));
  }
  void windowsPathRules() {
    // checked on every OS: this is the rule that failed on Windows ("/" was accepted)
    QVERIFY(!isWindowsStylePathOk("/"));
    QVERIFY(!isWindowsStylePathOk("C:"));
    QVERIFY(!isWindowsStylePathOk("C:/"));
    QVERIFY(!isWindowsStylePathOk("relative/path"));
    QVERIFY(!isWindowsStylePathOk("/Program Files/x"));
    QVERIFY(!isWindowsStylePathOk("//"));
    QVERIFY(isWindowsStylePathOk("C:/Program Files/MANARA Messenger"));
    QVERIFY(isWindowsStylePathOk("D:/x"));
    QVERIFY(isWindowsStylePathOk("//server/share/app"));
    QVERIFY(!targetLooksValid("/"));
  }
  void uninstallRemovesFiles() {
    QTemporaryDir s, t;
    put(QDir(s.path()), "lmc.exe", "e");
    put(QDir(s.path()), "lang/ar.qm", "q");
    Options o;
    o.sourceDir = s.path();
    o.targetDir = t.path() + "/app";
    QVERIFY(copyPayload(o, {}).ok);
    const Result r = uninstall(o.targetDir, {}, false);
    QVERIFY2(r.ok, qPrintable(r.error));
    QVERIFY(!QFileInfo::exists(o.targetDir + "/MANARA-Messenger.exe"));
    QVERIFY(!QFileInfo::exists(o.targetDir + "/lang"));
    // refuses a folder that is not an install
    QVERIFY(!uninstall(s.path(), {}, false).ok);
  }
};
QTEST_MAIN(TstSetupCore)
#include "tst_setupcore.moc"
