// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>

//  System-wide hotkey (Windows: RegisterHotKey). Where it is not supported, or when another program
//  already owns the combination, registerKey() returns false and the app simply goes without it.
class GlobalHotkey : public QObject, public QAbstractNativeEventFilter {
  Q_OBJECT
public:
  explicit GlobalHotkey(QObject* parent = nullptr);
  ~GlobalHotkey() override;
  static bool isSupported();
  //  Ctrl+Alt+S
  bool registerScreenshotKey();
  void unregisterKey();
  bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

signals:
  void triggered();

private:
  bool registered = false;
};
