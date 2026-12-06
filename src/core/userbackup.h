// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QString>

//  Backup and restore of the user's own data (settings, identity keys, history, transfer records).
//    create():  copies every source into  <destParent>/MANARA-backup-<stamp>/<name>  plus a manifest.
//    stage():   copies a chosen backup into the "pending" folder; the running program is not touched.
//    applyPending(): runs at the NEXT start, before anything is open: the current data is set aside as
//                    "<path>.before-restore" and the staged copy takes its place; if anything fails the
//                    old data is put back.
//  Nothing here deletes the user's data: the replaced copy always stays beside it.
namespace UserBackup {

struct Source {
  QString name;   // short name used inside the backup ("settings", "appdata", "localdata")
  QString path;   // file or folder on disk
  bool isDir;
};

inline const char* kManifest = "manifest.txt";
inline const char* kMagic = "MANARA-BACKUP 1";

inline bool copyTree(const QString& from, const QString& to, const QStringList& skipTopLevel = QStringList()) {
  const QDir src(from);
  if(!src.exists() || !QDir().mkpath(to))
    return false;
  QDirIterator it(from, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories);
  while(it.hasNext()) {
    const QString abs = it.next();
    const QString rel = src.relativeFilePath(abs);
    if(skipTopLevel.contains(rel.section(QLatin1Char('/'), 0, 0)))
      continue;
    const QString dst = QDir(to).filePath(rel);
    if(it.fileInfo().isDir()) {
      if(!QDir().mkpath(dst))
        return false;
      continue;
    }
    QDir().mkpath(QFileInfo(dst).absolutePath());
    QFile::remove(dst);
    if(!QFile::copy(abs, dst))
      return false;
  }
  return true;
}

inline bool isBackup(const QString& dir) {
  QFile f(QDir(dir).filePath(QLatin1String(kManifest)));
  if(!f.open(QIODevice::ReadOnly))
    return false;
  return QString::fromUtf8(f.readLine()).trimmed() == QLatin1String(kMagic);
}

inline bool create(const QList<Source>& sources, const QString& destParent, QString* outDir, QString* error) {
  const QString dir = QDir(destParent).filePath(QStringLiteral("MANARA-backup-") +
                                                QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
  if(!QDir().mkpath(dir)) {
    if(error)
      *error = QStringLiteral("cannot create ") + dir;
    return false;
  }
  QString manifest = QString::fromLatin1(kMagic) + QLatin1Char('\n');
  for(const Source& s : sources) {
    if(!QFileInfo::exists(s.path))
      continue;   // nothing to back up (for example no history yet)
    const QString target = QDir(dir).filePath(s.name);
    const bool ok = s.isDir ? copyTree(s.path, target, QStringList() << QStringLiteral("logs") << QStringLiteral("restore-pending"))
                            : QFile::copy(s.path, target);
    if(!ok) {
      if(error)
        *error = QStringLiteral("cannot copy ") + s.path;
      return false;
    }
    manifest += s.name + QLatin1Char('\t') + (s.isDir ? QLatin1String("dir") : QLatin1String("file")) + QLatin1Char('\n');
  }
  QFile m(QDir(dir).filePath(QLatin1String(kManifest)));
  if(!m.open(QIODevice::WriteOnly) || m.write(manifest.toUtf8()) < 0) {
    if(error)
      *error = QStringLiteral("cannot write the manifest");
    return false;
  }
  m.close();
  if(outDir)
    *outDir = dir;
  return true;
}

inline bool stage(const QString& backupDir, const QString& pendingDir, QString* error) {
  if(!isBackup(backupDir)) {
    if(error)
      *error = QStringLiteral("not a MANARA backup");
    return false;
  }
  QDir(pendingDir).removeRecursively();
  if(!copyTree(backupDir, pendingDir)) {
    QDir(pendingDir).removeRecursively();
    if(error)
      *error = QStringLiteral("cannot stage the backup");
    return false;
  }
  return true;
}

//  Returns the number of entries restored. A failed entry is rolled back and reported through `error`.
inline int applyPending(const QString& pendingDir, const QList<Source>& targets, QString* error) {
  if(!isBackup(pendingDir))
    return 0;
  int done = 0;
  for(const Source& t : targets) {
    const QString staged = QDir(pendingDir).filePath(t.name);
    if(!QFileInfo::exists(staged))
      continue;
    const QString aside = t.path + QStringLiteral(".before-restore");
    if(QFileInfo::exists(aside)) {
      if(t.isDir)
        QDir(aside).removeRecursively();
      else
        QFile::remove(aside);
    }
    const bool hadOld = QFileInfo::exists(t.path);
    if(hadOld && !QFile::rename(t.path, aside)) {
      if(error)
        *error = QStringLiteral("cannot set aside ") + t.path;
      continue;
    }
    QDir().mkpath(QFileInfo(t.path).absolutePath());
    const bool ok = t.isDir ? copyTree(staged, t.path) : QFile::copy(staged, t.path);
    if(ok) {
      ++done;
    } else {
      if(t.isDir)
        QDir(t.path).removeRecursively();
      else
        QFile::remove(t.path);
      if(hadOld)
        QFile::rename(aside, t.path);
      if(error)
        *error = QStringLiteral("cannot restore ") + t.name;
    }
  }
  QDir(pendingDir).removeRecursively();
  return done;
}

}  // namespace UserBackup
