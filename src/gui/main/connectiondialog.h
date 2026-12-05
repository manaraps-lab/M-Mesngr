// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
//  "Why can't I see this device?": type the other device's address, get a plain explanation, and add it
//  to the discovery targets so the program looks for it directly (useful across subnets, e.g. cable <-> Wi-Fi).
#pragma once

#include <QDialog>

class QLineEdit;
class QPlainTextEdit;
class QPushButton;

class lmcConnectionDialog : public QDialog {
  Q_OBJECT
public:
  explicit lmcConnectionDialog(QWidget* parent = nullptr);

signals:
  void addressAdded(const QString& address);   // the program should start probing this address now

private slots:
  void check();
  void addAndSearch();

private:
  QString address() const;
  QLineEdit* addressEdit;
  QPlainTextEdit* resultView;
  QPushButton* checkButton;
  QPushButton* addButton;
};
