// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QDir>
#include <QList>
#include <QStandardPaths>
#include "userbackup.h"

//  Where the user's data lives (the same locations the program itself uses) and where a restore waits.
namespace UserDataPaths {

inline QString localDir() { return QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)); }
inline QString roamingDir() { return QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)); }

//  Next to (not inside) the data folders, so replacing them never moves the staged copy.
inline QString pendingDir() { return localDir() + QStringLiteral("-restore-pending"); }

inline QList<UserBackup::Source> sources(const QString& settingsFile) {
  QList<UserBackup::Source> l;
  if(!settingsFile.isEmpty())
    l.append({QStringLiteral("settings"), settingsFile, false});
  l.append({QStringLiteral("localdata"), localDir(), true});
  if(roamingDir() != localDir())
    l.append({QStringLiteral("appdata"), roamingDir(), true});
  return l;
}

}  // namespace UserDataPaths
