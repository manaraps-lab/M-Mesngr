// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QDialog>

class QPlainTextEdit;

//  Network diagnostics report in the unified modal: shows the report, lets the user refresh it,
//  copy it or save it. The report holds no messages or file names but does list network addresses.
class lmcDiagnosticsDialog : public QDialog {
  Q_OBJECT
public:
  explicit lmcDiagnosticsDialog(QWidget* parent = nullptr);
  QString reportText() const;

signals:
  void findDeviceRequested();

private:
  void refresh();
  void copyAll();
  void saveToFile();
  QPlainTextEdit* view;
};
