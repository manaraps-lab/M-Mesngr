// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "installcore.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QThread>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>

#ifdef Q_OS_WIN
#include <QSettings>
#include <windows.h>
#endif

namespace SetupCore {

static bool skipFile(const QString& rel) {
  const QString name = QFileInfo(rel).fileName();
  if(name.compare(QLatin1String(kSetupExe), Qt::CaseInsensitive) == 0 ||
     name.compare(QLatin1String(kRedist), Qt::CaseInsensitive) == 0 ||
     name.compare(QLatin1String(kUninstaller), Qt::CaseInsensitive) == 0)
    return true;
  return name.endsWith(QLatin1String(".pdb"), Qt::CaseInsensitive) ||
         name.endsWith(QLatin1String(".ilk"), Qt::CaseInsensitive);
}

QStringList payloadFiles(const QString& sourceDir) {
  QStringList out;
  const QDir root(sourceDir);
  QDirIterator it(sourceDir, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
  while(it.hasNext()) {
    it.next();
    const QString rel = root.relativeFilePath(it.filePath());
    if(!skipFile(rel))
      out << rel;
  }
  out.sort();
  return out;
}

QString installedName(const QString& relative) {
  if(relative.compare(QLatin1String(kBuildExe), Qt::CaseInsensitive) == 0)
    return QLatin1String(kAppExe);
  return relative;
}

qint64 payloadSize(const QString& sourceDir) {
  qint64 total = 0;
  for(const QString& rel : payloadFiles(sourceDir))
    total += QFileInfo(QDir(sourceDir).filePath(rel)).size();
  return total;
}

qint64 freeSpace(const QString& path) {
  QString p = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
  while(!p.isEmpty() && !QFileInfo::exists(p)) {
    const int cut = p.lastIndexOf(QLatin1Char('/'));
    if(cut <= 0) {
      p = (cut == 0) ? QStringLiteral("/") : QString();
      break;
    }
    p = p.left(cut);
  }
  if(p.isEmpty())
    return -1;
  const QStorageInfo si(p);
  return si.isValid() ? si.bytesAvailable() : -1;
}

//  Pure string rules (same on every OS, so they can be tested anywhere):
//  a Windows path must start with a drive letter ("C:/...") or a UNC share ("//host/share"), and a
//  drive root ("C:", "C:/") or a lone "/" is never an acceptable install folder.
bool isWindowsStylePathOk(const QString& cleanPath) {
  const QString c = cleanPath;
  const bool drive = c.size() >= 3 && c.at(0).isLetter() && c.at(1) == QLatin1Char(':') && c.at(2) == QLatin1Char('/');
  const bool unc = c.startsWith(QLatin1String("//")) && c.size() > 2;
  if(!drive && !unc)
    return false;
  if(drive && c.size() <= 3)
    return false;   // "C:/"
  return true;
}

bool targetLooksValid(const QString& path) {
  const QString p = QDir::cleanPath(path.trimmed());
  if(p.isEmpty() || p == QLatin1String("/"))
    return false;
#ifdef Q_OS_WIN
  if(!isWindowsStylePathOk(p))
    return false;
#else
  if(!p.startsWith(QLatin1Char('/')))
    return false;
#endif
  const QFileInfo fi(p);
  if(fi.exists() && !fi.isDir())
    return false;
  return !QDir(p).isRoot();
}

Result copyPayload(const Options& options, const Progress& progress, const std::function<bool()>& cancelled) {
  Result r;
  const QStringList files = payloadFiles(options.sourceDir);
  const QString exeProbe = QDir(options.sourceDir).filePath(QLatin1String(kBuildExe));
  if(!QFileInfo::exists(exeProbe) && !QFileInfo::exists(QDir(options.sourceDir).filePath(QLatin1String(kAppExe)))) {
    r.error = QStringLiteral("program files not found next to the installer");
    return r;
  }
  if(!targetLooksValid(options.targetDir)) {
    r.error = QStringLiteral("invalid install folder");
    return r;
  }
  if(!QDir().mkpath(options.targetDir)) {
    r.error = QStringLiteral("cannot create the install folder");
    return r;
  }
  qint64 total = 0;
  for(const QString& rel : files)
    total += QFileInfo(QDir(options.sourceDir).filePath(rel)).size();
  qint64 done = 0;
  const QDir src(options.sourceDir), dst(options.targetDir);
  for(const QString& rel : files) {
    if(cancelled && cancelled()) {
      r.error = QStringLiteral("cancelled");
      return r;
    }
    const QString from = src.filePath(rel);
    const QString to = dst.filePath(installedName(rel));
    QDir().mkpath(QFileInfo(to).absolutePath());
    QFile in(from);
    if(!in.open(QIODevice::ReadOnly)) {
      r.error = QStringLiteral("cannot read ") + rel;
      return r;
    }
    QSaveFile out(to);   // writes to a temp file and renames: no half-written files
    if(!out.open(QIODevice::WriteOnly)) {
      r.error = QStringLiteral("cannot write ") + QDir::toNativeSeparators(to) + QStringLiteral(" (is the program running?)");
      return r;
    }
    while(!in.atEnd()) {
      const QByteArray chunk = in.read(1 << 20);
      if(chunk.isEmpty() && !in.atEnd()) {
        r.error = QStringLiteral("read error in ") + rel;
        return r;
      }
      if(out.write(chunk) != chunk.size()) {
        r.error = QStringLiteral("write error (disk full?) in ") + rel;
        return r;
      }
      done += chunk.size();
      if(progress)
        progress(total > 0 ? int(done * 100 / total) : 100, rel);
    }
    if(!out.commit()) {
      r.error = QStringLiteral("cannot finish ") + QDir::toNativeSeparators(to);
      return r;
    }
  }
  if(progress)
    progress(100, QString());
  r.ok = true;
  return r;
}

#ifdef Q_OS_WIN
static int runHidden(const QString& program, const QStringList& args, int timeoutMs = 60000, QString* output = nullptr) {
  QProcess p;
  p.setProcessChannelMode(QProcess::MergedChannels);
  p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* a) { a->flags |= CREATE_NO_WINDOW; });
  p.start(program, args);
  if(!p.waitForFinished(timeoutMs)) {
    p.kill();
    return -2;
  }
  if(output)
    *output = QString::fromLocal8Bit(p.readAll());
  return p.exitCode();
}

static QString startMenuDir() {
  return QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation) + QLatin1Char('/') + QLatin1String(kProduct);
}
#endif

QStringList registerWindows(const Options& options, const QString& version) {
  QStringList notes;
#ifdef Q_OS_WIN
  const QString dir = QDir::toNativeSeparators(QDir(options.targetDir).absolutePath());
  const QString app = QDir(options.targetDir).filePath(QLatin1String(kAppExe));
  const QString uninst = QDir(options.targetDir).filePath(QLatin1String(kUninstaller));

  // Runtime (same silent switches the NSIS installer uses). 3010 = reboot required, still fine.
  const QString redist = QDir(options.sourceDir).filePath(QLatin1String(kRedist));
  if(QFileInfo::exists(redist)) {
    const int rc = runHidden(redist, {QStringLiteral("/quiet"), QStringLiteral("/norestart")}, 300000);
    if(rc != 0 && rc != 1638 && rc != 3010 && rc != 1641)
      notes << QStringLiteral("VC++ runtime installer returned %1").arg(rc);
  }

  // Uninstaller = this setup program under its uninstall name.
  const QString self = QCoreApplication::applicationFilePath();
  QFile::remove(uninst);
  if(!QFile::copy(self, uninst))
    notes << QStringLiteral("could not create the uninstaller");

  // Uninstall entry (all users).
  const QString key = QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\%1").arg(QLatin1String(kProduct));
  QSettings reg(key, QSettings::NativeFormat);
  reg.setValue(QStringLiteral("DisplayName"), QLatin1String(kProduct));
  reg.setValue(QStringLiteral("UninstallString"), QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(uninst)));
  reg.setValue(QStringLiteral("InstallLocation"), dir);
  reg.setValue(QStringLiteral("DisplayIcon"), QDir::toNativeSeparators(app) + QStringLiteral(",0"));
  reg.setValue(QStringLiteral("DisplayVersion"), version);
  reg.setValue(QStringLiteral("Publisher"), QLatin1String(kProduct));
  reg.setValue(QStringLiteral("URLInfoAbout"), QStringLiteral("https://github.com/manaraps-lab/M-Mesngr"));
  reg.setValue(QStringLiteral("NoModify"), 1);
  reg.setValue(QStringLiteral("NoRepair"), 1);
  reg.sync();
  if(reg.status() != QSettings::NoError)
    notes << QStringLiteral("could not write the uninstall entry");
  QSettings appKey(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\%1\\%1").arg(QLatin1String(kProduct)), QSettings::NativeFormat);
  appKey.setValue(QStringLiteral("InstallDir"), dir);
  appKey.setValue(QStringLiteral("Version"), version);
  appKey.sync();

  // Firewall: inbound TCP + UDP for this program, every profile (discovery depends on it).
  if(options.firewallRules) {
    const QString name = QLatin1String(kProduct);
    runHidden(QStringLiteral("netsh"), {QStringLiteral("advfirewall"), QStringLiteral("firewall"), QStringLiteral("delete"), QStringLiteral("rule"), QStringLiteral("name=") + name}, 20000);
    for(const char* proto : {"TCP", "UDP"}) {
      const int rc = runHidden(QStringLiteral("netsh"),
                               {QStringLiteral("advfirewall"), QStringLiteral("firewall"), QStringLiteral("add"), QStringLiteral("rule"),
                                QStringLiteral("name=") + name, QStringLiteral("dir=in"), QStringLiteral("action=allow"),
                                QStringLiteral("program=") + QDir::toNativeSeparators(app), QStringLiteral("enable=yes"),
                                QStringLiteral("profile=any"), QStringLiteral("protocol=") + QLatin1String(proto)},
                               20000);
      if(rc != 0)
        notes << QStringLiteral("firewall rule (%1) was not added, exit code %2").arg(QLatin1String(proto)).arg(rc);
    }
  }

  // Shortcuts.
  if(options.startMenu) {
    QDir().mkpath(startMenuDir());
    if(!QFile::link(app, startMenuDir() + QLatin1Char('/') + QLatin1String(kProduct) + QStringLiteral(".lnk")))
      notes << QStringLiteral("start menu shortcut failed");
    QFile::link(uninst, startMenuDir() + QStringLiteral("/Uninstall ") + QLatin1String(kProduct) + QStringLiteral(".lnk"));
  }
  if(options.desktopShortcut) {
    const QString desk = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if(!QFile::link(app, desk + QLatin1Char('/') + QLatin1String(kProduct) + QStringLiteral(".lnk")))
      notes << QStringLiteral("desktop shortcut failed");
  }

  // Let the program register its start-with-Windows setting (what the NSIS installer does).
  runHidden(app, {QStringLiteral("/silent"), QStringLiteral("/sync"), QStringLiteral("/quit")}, 20000);
#else
  Q_UNUSED(options);
  Q_UNUSED(version);
#endif
  return notes;
}

QStringList unregisterWindows(const QString& targetDir) {
  QStringList notes;
#ifdef Q_OS_WIN
  Q_UNUSED(targetDir);
  runHidden(QStringLiteral("netsh"), {QStringLiteral("advfirewall"), QStringLiteral("firewall"), QStringLiteral("delete"), QStringLiteral("rule"), QStringLiteral("name=") + QLatin1String(kProduct)}, 20000);
  QDir(startMenuDir()).removeRecursively();
  QFile::remove(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) + QLatin1Char('/') + QLatin1String(kProduct) + QStringLiteral(".lnk"));
  QSettings(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"), QSettings::NativeFormat)
      .remove(QLatin1String(kProduct));
  QSettings(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\%1").arg(QLatin1String(kProduct)), QSettings::NativeFormat).clear();
#else
  Q_UNUSED(targetDir);
#endif
  return notes;
}

bool needsRelocation(const QString& appDir) {
  return QFileInfo::exists(QDir(appDir).filePath(QLatin1String(kAppExe)));
}

QString relocateCopy(const QString& fromDir, QString* error) {
  const QString base = QDir::tempPath() + QStringLiteral("/MANARA-Uninstall-") +
                       QString::number(QDateTime::currentMSecsSinceEpoch(), 16);
  if(!QDir().mkpath(base)) {
    if(error)
      *error = QStringLiteral("cannot create ") + base;
    return QString();
  }
  QDir from(fromDir);
  QDirIterator it(fromDir, QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories);
  while(it.hasNext()) {
    const QString f = it.next();
    const QString rel = from.relativeFilePath(f);
    const QString dst = base + QLatin1Char('/') + rel;
    QDir().mkpath(QFileInfo(dst).absolutePath());
    if(!QFile::copy(f, dst)) {
      if(error)
        *error = QStringLiteral("cannot copy ") + rel;
      QDir(base).removeRecursively();
      return QString();
    }
  }
  return base;
}

void cleanupRelocated(const QString& tempDir) {
  if(tempDir.isEmpty() || !tempDir.contains(QLatin1String("MANARA-Uninstall-")))
    return;   // never delete anything that is not one of our own temp copies
#ifdef Q_OS_WIN
  //  native command line: Qt's own argument quoting breaks "&" and quotes for cmd.exe
  QProcess p;
  p.setProgram(QStringLiteral("cmd.exe"));
  p.setNativeArguments(QStringLiteral("/d /s /c \"ping 127.0.0.1 -n 4 >nul & rmdir /s /q \"%1\"\"")
                           .arg(QDir::toNativeSeparators(tempDir)));
  p.startDetached();
#else
  QDir(tempDir).removeRecursively();
#endif
}

Result uninstall(const QString& targetDir, const Progress& progress, bool touchSystem) {
  Result r;
  if(!targetLooksValid(targetDir) || !QFileInfo(QDir(targetDir).filePath(QLatin1String(kAppExe))).exists()) {
    r.error = QStringLiteral("not a MANARA Messenger folder");
    return r;
  }
  const QString self = QDir::cleanPath(QCoreApplication::applicationFilePath());
  QStringList files;
  QDirIterator it(targetDir, QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories);
  while(it.hasNext())
    files << it.next();
  int n = 0, failed = 0;
  for(const QString& f : files) {
    ++n;
    if(QDir::cleanPath(f) == self)
      continue;   // the running uninstaller is removed afterwards
    //  a few tries: antivirus or the just-closed program may still hold the file for a moment
    bool removed = QFile::remove(f);
    for(int retry = 0; !removed && retry < 6; retry++) {
      QThread::msleep(250);
      removed = QFile::remove(f);
    }
    if(!removed) {
      ++failed;
      r.notes << QStringLiteral("could not remove ") + QDir::toNativeSeparators(f);
    }
    if(progress)
      progress(int(n * 100 / qMax<qsizetype>(1, files.size())), QFileInfo(f).fileName());
  }
  if(touchSystem)
    r.notes << unregisterWindows(targetDir);
  // remove now-empty folders (deepest first)
  QStringList dirs;
  QDirIterator di(targetDir, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
  while(di.hasNext())
    dirs << di.next();
  std::sort(dirs.begin(), dirs.end(), [](const QString& a, const QString& b) { return a.size() > b.size(); });
  for(const QString& d : dirs)
    QDir().rmdir(d);
#ifdef Q_OS_WIN
  if(QFileInfo(self).dir().absolutePath() == QDir(targetDir).absolutePath()) {
    // a program cannot delete itself: let a detached cmd do it after we exit
    QProcess::startDetached(QStringLiteral("cmd.exe"),
                            {QStringLiteral("/c"), QStringLiteral("ping 127.0.0.1 -n 3 >nul & del /f /q \"%1\" & rmdir \"%2\"")
                                                      .arg(QDir::toNativeSeparators(self), QDir::toNativeSeparators(targetDir))});
  }
#endif
  r.ok = failed == 0;
  if(!r.ok)
    r.error = QStringLiteral("%1 file(s) could not be removed").arg(failed);
  return r;
}

}  // namespace SetupCore
