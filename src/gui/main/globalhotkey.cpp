// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include "globalhotkey.h"

#include <QCoreApplication>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace {
constexpr int kHotkeyId = 0x4D41;   // "MA"
}
#endif

GlobalHotkey::GlobalHotkey(QObject* parent) : QObject(parent) {}

GlobalHotkey::~GlobalHotkey() { unregisterKey(); }

bool GlobalHotkey::isSupported() {
#ifdef Q_OS_WIN
  return true;
#else
  return false;
#endif
}

bool GlobalHotkey::registerScreenshotKey() {
#ifdef Q_OS_WIN
  if(registered)
    return true;
  registered = RegisterHotKey(nullptr, kHotkeyId, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'S') != 0;
  if(registered)
    QCoreApplication::instance()->installNativeEventFilter(this);
  return registered;
#else
  return false;
#endif
}

void GlobalHotkey::unregisterKey() {
#ifdef Q_OS_WIN
  if(registered) {
    UnregisterHotKey(nullptr, kHotkeyId);
    QCoreApplication::instance()->removeNativeEventFilter(this);
    registered = false;
  }
#endif
}

bool GlobalHotkey::nativeEventFilter(const QByteArray& eventType, void* message, qintptr*) {
#ifdef Q_OS_WIN
  if(eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") {
    const MSG* msg = static_cast<const MSG*>(message);
    if(msg->message == WM_HOTKEY && int(msg->wParam) == kHotkeyId) {
      emit triggered();
      return true;
    }
  }
#else
  Q_UNUSED(eventType);
  Q_UNUSED(message);
#endif
  return false;
}
