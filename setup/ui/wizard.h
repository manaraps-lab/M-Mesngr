// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QWidget>
#include "installcore.h"

class QCloseEvent;
class QStackedWidget;
class QLabel;
class QLineEdit;
class QCheckBox;
class QPushButton;
class QPropertyAnimation;
class RingProgress;

//  MANARA Setup wizard (preview). Install: welcome > location > installing > done.
//  Uninstall: confirm > removing > done.
class Wizard : public QWidget {
  Q_OBJECT
public:
  Wizard(bool uninstallMode, const QString& sourceDir, const QString& version, bool arabic, QWidget* parent = nullptr);
  void showPage(int index);      // used by --screenshot
  int pageCount() const;
  void setTarget(const QString& dir);

protected:
  void closeEvent(QCloseEvent*) override;

private slots:
  void next();
  void back();
  void browse();
  void toggleLanguage();

private:
  enum Page { Welcome, Location, Working, Done };
  void buildUi();
  void retranslate();
  void startInstall();
  void startUninstall();
  void finish(bool ok, const QString& message);
  void fadeTo(int index);
  void updateButtons();
  QString tr2(const char* en, const QString& ar) const;
  void closeRunningApp();

  bool uninstallMode;
  QString sourceDir;
  QString version;
  bool arabic;
  bool busy = false;
  bool cancelRequested = false;
  bool succeeded = false;
  QString resultText;

  QStackedWidget* stack = nullptr;
  QWidget* side = nullptr;
  QLabel* sideTitle = nullptr;
  QLabel* sideSub = nullptr;
  QLabel* welcomeTitle = nullptr;
  QLabel* welcomeText = nullptr;
  QLabel* locTitle = nullptr;
  QLabel* locHint = nullptr;
  QLabel* spaceInfo = nullptr;
  QLineEdit* pathEdit = nullptr;
  QPushButton* browseBtn = nullptr;
  QCheckBox* desktopCk = nullptr;
  QCheckBox* menuCk = nullptr;
  QCheckBox* firewallCk = nullptr;
  QCheckBox* keepHistoryCk = nullptr;
  QCheckBox* keepConfigCk = nullptr;
  QLabel* workTitle = nullptr;
  QLabel* workFile = nullptr;
  RingProgress* ring = nullptr;
  QLabel* doneTitle = nullptr;
  QLabel* doneText = nullptr;
  QLabel* noteText = nullptr;
  QCheckBox* launchCk = nullptr;
  QPushButton* langBtn = nullptr;
  QPushButton* backBtn = nullptr;
  QPushButton* nextBtn = nullptr;
  QPushButton* cancelBtn = nullptr;
  QStringList notes;
};
