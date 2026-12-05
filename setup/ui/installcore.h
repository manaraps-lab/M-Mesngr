// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// MANARA Setup (preview): the install / uninstall engine, free of any UI so it can be tested.
// It mirrors what setup-classic.nsi does: copy the release tree (lmc.exe becomes
// MANARA-Messenger.exe), VC++ runtime, firewall rules for all profiles, shortcuts, uninstall entry.
#pragma once

#include <QDir>
#include <QString>
#include <QStringList>
#include <functional>

namespace SetupCore {

constexpr const char* kProduct = "MANARA Messenger";
constexpr const char* kAppExe = "MANARA-Messenger.exe";
constexpr const char* kBuildExe = "lmc.exe";
constexpr const char* kUninstaller = "Uninstall-MANARA-Messenger.exe";
constexpr const char* kSetupExe = "MANARA-Setup.exe";
constexpr const char* kRedist = "vc_redist.x64.exe";

struct Options {
  QString sourceDir;     // folder that holds the release tree (and this setup program)
  QString targetDir;     // where to install
  bool desktopShortcut = true;
  bool startMenu = true;
  bool firewallRules = true;
};

struct Result {
  bool ok = false;
  QString error;      // first fatal problem, empty when ok
  QStringList notes;  // non-fatal notes (e.g. firewall rule could not be added)
};

using Progress = std::function<void(int percent, const QString& currentFile)>;

//  Files of the payload, relative to sourceDir, as installed (lmc.exe -> MANARA-Messenger.exe is a rename on copy).
QStringList payloadFiles(const QString& sourceDir);
//  Name a payload file gets in the target.
QString installedName(const QString& relative);
qint64 payloadSize(const QString& sourceDir);
//  Free bytes at `path` (nearest existing parent), -1 when unknown.
qint64 freeSpace(const QString& path);
//  True when the folder looks like a usable install target (absolute, not a drive root).
bool targetLooksValid(const QString& path);
//  Pure rule used by targetLooksValid on Windows (exposed for tests).
bool isWindowsStylePathOk(const QString& cleanPath);

//  Copies the payload. `cancelled` is polled between files. Never leaves a half-written file behind.
Result copyPayload(const Options& options, const Progress& progress, const std::function<bool()>& cancelled = {});

//  Windows-only system registration; on other systems these do nothing (and return no notes).
QStringList registerWindows(const Options& options, const QString& version);
QStringList unregisterWindows(const QString& targetDir);

//  Uninstall: removes the files of the target folder (keeps the running uninstaller, which is
//  deleted afterwards by a detached cmd) and, on Windows, the registrations.
//  `touchSystem=false` skips firewall/registry/shortcut removal (used by tests).
Result uninstall(const QString& targetDir, const Progress& progress, bool touchSystem = true);

//  A running Qt program holds its own DLLs open, so an uninstaller started from inside the install folder cannot
//  delete them. It therefore copies itself (and the whole folder) to a temp folder, restarts from there and removes
//  the real folder. needsRelocation: are we running from an installed folder? relocateCopy: make the temp copy
//  (returns its path, empty + error on failure). cleanupRelocated: remove that temp copy once we have exited.
bool needsRelocation(const QString& appDir);
QString relocateCopy(const QString& fromDir, QString* error);
void cleanupRelocated(const QString& tempDir);

}  // namespace SetupCore
