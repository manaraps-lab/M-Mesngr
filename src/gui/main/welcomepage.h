// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QPushButton>
#include <QWidget>

class QLabel;

//  One quick-shortcut card of the welcome page: painted icon, title, short text and optional key caps.
class ShortcutCard : public QPushButton {
  Q_OBJECT
public:
  enum Icon { Screenshot, QuickFile, GroupChat };
  ShortcutCard(Icon icon, const QString& title, const QString& text, QWidget* parent = nullptr);
  void setTexts(const QString& title, const QString& text);
  //  Shows the key caps (e.g. {"Ctrl","Alt","S"}) under the text; empty hides them.
  void setKeys(const QStringList& keys);
  QSize sizeHint() const override { return QSize(210, 170); }

private:
  QLabel* titleLabel;
  QLabel* textLabel;
  QWidget* keyRow;
};

//  Workspace page shown when no conversation is open: welcome card + three shortcut cards.
class WelcomePage : public QWidget {
  Q_OBJECT
public:
  explicit WelcomePage(QWidget* parent = nullptr);
  void setUserName(const QString& name);
  QLabel* hintLabel() const { return hint; }
  QLabel* overviewLabel() const { return overview; }
  ShortcutCard* screenshotCard() const { return cardShot; }
  ShortcutCard* fileCard() const { return cardFile; }
  ShortcutCard* groupCard() const { return cardGroup; }
  void retranslate();

signals:
  void screenshotRequested();
  void quickFileRequested();
  void groupChatRequested();

private:
  QString userName;
  QLabel* heading;
  QLabel* hint;
  QLabel* overview;
  ShortcutCard* cardShot;
  ShortcutCard* cardFile;
  ShortcutCard* cardGroup;
};
