// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include "crashguard.h"

#include <QDir>
#include <QFile>
#include <QTextStream>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdio>
#endif

namespace {
QString g_marker;
bool g_badLastRun = false;

#ifdef Q_OS_WIN
wchar_t g_crashPath[MAX_PATH * 2] = {0};

LONG WINAPI crashFilter(EXCEPTION_POINTERS* info) {
  if(g_crashPath[0] && info && info->ExceptionRecord) {
    HANDLE h = CreateFileW(g_crashPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if(h != INVALID_HANDLE_VALUE) {
      char buf[160];
      const int n = std::snprintf(buf, sizeof(buf), "CRASH code=0x%08lX addr=%p\r\n",
                                  static_cast<unsigned long>(info->ExceptionRecord->ExceptionCode),
                                  info->ExceptionRecord->ExceptionAddress);
      DWORD written = 0;
      if(n > 0)
        WriteFile(h, buf, static_cast<DWORD>(n), &written, nullptr);
      CloseHandle(h);
    }
  }
  return EXCEPTION_CONTINUE_SEARCH;   // let Windows do its normal handling
}
#endif
}  // namespace

void CrashGuard::install(const QString& dir) {
  QDir().mkpath(dir);
  g_marker = QDir(dir).filePath(QStringLiteral("running.marker"));
  g_badLastRun = QFile::exists(g_marker);
  QFile f(g_marker);
  if(f.open(QIODevice::WriteOnly))
    f.write("running\n");
#ifdef Q_OS_WIN
  const QString crash = QDir::toNativeSeparators(QDir(dir).filePath(QStringLiteral("crash.log")));
  if(crash.size() < qsizetype(MAX_PATH * 2) - 1) {   // a longer path simply goes without the crash note
    crash.toWCharArray(g_crashPath);
    g_crashPath[crash.size()] = L'\0';
    SetUnhandledExceptionFilter(crashFilter);
  }
#endif
}

void CrashGuard::markCleanExit() {
  if(!g_marker.isEmpty())
    QFile::remove(g_marker);
}

bool CrashGuard::previousRunEndedBadly() { return g_badLastRun; }

QStringList CrashGuard::recentCrashNotes(const QString& dir, int maxLines) {
  QFile f(QDir(dir).filePath(QStringLiteral("crash.log")));
  QStringList lines;
  if(!f.open(QIODevice::ReadOnly | QIODevice::Text))
    return lines;
  QTextStream in(&f);
  while(!in.atEnd()) {
    const QString l = in.readLine().trimmed();
    if(!l.isEmpty())
      lines << l;
  }
  while(lines.size() > maxLines)
    lines.removeFirst();
  return lines;
}
