// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QString>
#include <QStringList>

//  Tells whether the previous run ended badly and keeps a short crash note, so a problem on one computer
//  can be explained from the diagnostics report instead of guessed. It never stores message content.
//    - install(dir): the "running" marker is written; if one was already there, the last run did not exit cleanly.
//    - markCleanExit(): removes the marker (called from aboutToQuit).
//    - Windows: an unhandled exception appends "CRASH code=0x... addr=..." to crash.log in the same folder.
namespace CrashGuard {
void install(const QString& dir);
void markCleanExit();
bool previousRunEndedBadly();
QStringList recentCrashNotes(const QString& dir, int maxLines = 5);
}  // namespace CrashGuard
