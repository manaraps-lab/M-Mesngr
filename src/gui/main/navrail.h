// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QAbstractButton>
#include <QWidget>

//  Vertical navigation rail of the unified window: logo tile, Chats / Files / Groups /
//  Broadcast on top, theme switch and Settings at the bottom. Icons are painted (no assets).
class RailButton : public QAbstractButton {
  Q_OBJECT
public:
  enum Kind { Chats, Files, Groups, Broadcast, Settings, ThemeLight, ThemeDark };
  explicit RailButton(Kind kind, QWidget* parent = nullptr);
  void setKind(Kind kind);
  Kind kind() const { return kindValue; }
  void setBadge(int count);
  int badge() const { return badgeCount; }
  QSize sizeHint() const override { return QSize(52, 52); }

protected:
  void paintEvent(QPaintEvent* event) override;
  void enterEvent(QEnterEvent* event) override;
  void leaveEvent(QEvent* event) override;

private:
  Kind kindValue;
  int badgeCount = 0;
  bool hovered = false;
};

class NavRail : public QWidget {
  Q_OBJECT
public:
  explicit NavRail(QWidget* parent = nullptr);
  void setDark(bool dark);
  void setFilesBadge(int count);
  RailButton* chatsButton() const { return chats; }

signals:
  void chatsClicked();
  void filesClicked();
  void groupsClicked();
  void broadcastClicked();
  void settingsClicked();
  void themeClicked();

private:
  RailButton* chats;
  RailButton* files;
  RailButton* groups;
  RailButton* broadcast;
  RailButton* theme;
  RailButton* settings;
};
