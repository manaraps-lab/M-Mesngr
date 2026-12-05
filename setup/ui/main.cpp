// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// MANARA Setup (preview). Run it to install; run it as Uninstall-MANARA-Messenger.exe (or with --uninstall) to remove.
//   --lang ar|en        force the language          --target DIR   preset the install folder
//   --screenshot DIR    render every page to PNG and exit (used for layout checks)
#include "installcore.h"
#include "wizard.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QTimer>

#ifndef SETUP_VERSION
#define SETUP_VERSION "dev"
#endif

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  const QStringList args = app.arguments();
  auto value = [&](const QString& name) {
    const int i = args.indexOf(name);
    return (i >= 0 && i + 1 < args.size()) ? args.at(i + 1) : QString();
  };
  const QString exeName = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
  const bool uninstall = args.contains(QStringLiteral("--uninstall")) ||
                         exeName.startsWith(QStringLiteral("Uninstall"), Qt::CaseInsensitive);
  bool arabic = QLocale::system().language() == QLocale::Arabic;
  const QString lang = value(QStringLiteral("--lang"));
  if(!lang.isEmpty())
    arabic = lang.startsWith(QLatin1String("ar"));

  const QString appDir = QCoreApplication::applicationDirPath();
  const bool relocated = args.contains(QStringLiteral("--relocated"));
  //  Uninstaller started from the installed folder: restart from a temp copy so its own DLLs can be deleted.
  if(uninstall && !relocated && SetupCore::needsRelocation(appDir) && !args.contains(QStringLiteral("--screenshot"))) {
    QString err;
    const QString tmp = SetupCore::relocateCopy(appDir, &err);
    if(!tmp.isEmpty()) {
      QStringList next{QStringLiteral("--relocated"), QStringLiteral("--target"), appDir};
      if(!lang.isEmpty())
        next << QStringLiteral("--lang") << lang;
      if(QProcess::startDetached(QDir(tmp).filePath(exeName), next, tmp))
        return 0;
      SetupCore::cleanupRelocated(tmp);
    }
    // could not relocate: carry on in place (a few files may then stay behind and are reported)
  }
  Wizard w(uninstall, appDir, QStringLiteral(SETUP_VERSION), arabic);
  if(uninstall)
    w.setTarget(appDir);
  if(!value(QStringLiteral("--target")).isEmpty())
    w.setTarget(value(QStringLiteral("--target")));

  const QString shots = value(QStringLiteral("--screenshot"));
  if(!shots.isEmpty()) {
    QDir().mkpath(shots);
    w.show();
    for(int i = 0; i < w.pageCount(); ++i) {
      w.showPage(i);
      app.processEvents();
      w.grab().save(QDir(shots).filePath(QStringLiteral("page%1.png").arg(i)));
    }
    return 0;
  }
  w.show();
  const int rc = app.exec();
  if(relocated)
    SetupCore::cleanupRelocated(appDir);
  return rc;
}
