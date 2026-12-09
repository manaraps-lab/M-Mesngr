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
  enum Kind { Chats, Files, Groups, Broadcast, Settings, ThemeLight, ThemeDark, Diagnostics };
  explicit RailButton(Kind kind, QWidget* parent = nullptr);
  void setKind(Kind kind);
  Kind kind() const { return kindValue; }
  void setBadge(int count);
  int badge() const { return badgeCount; }
  QSize sizeHint() const override { return QSize(48, 48); }

protected:
  void paintEvent(QPaintEvent* event) override;
  void enterEvent(QEnterEvent* event) override;
  void leaveEvent(QEvent* event) override;

private:
  Kind kindValue;
  int badgeCount = 0;
  bool hovered = false;
};

//  Small LAN status indicator: a dot with a soft pulse while the network is up.
class LanPulse : public QWidget {
  Q_OBJECT
public:
  explicit LanPulse(QWidget* parent = nullptr);
  void setOnline(bool online);
  bool online() const { return isOnline; }
  QSize sizeHint() const override { return QSize(48, 28); }

protected:
  void paintEvent(QPaintEvent* event) override;
  void showEvent(QShowEvent* event) override;
  void hideEvent(QHideEvent* event) override;

private:
  void tick();
  bool isOnline = false;
  qreal phase = 0;
  class QTimer* timer = nullptr;
};

class NavRail : public QWidget {
  Q_OBJECT
public:
  explicit NavRail(QWidget* parent = nullptr);
  void setDark(bool dark);
  void setFilesBadge(int count);
  void setChatsBadge(int count);
  void setLanOnline(bool online);
  //  Marks one of Chats/Files/Groups/Broadcast as the current one (active indicator).
  void setActive(RailButton::Kind kind);
  RailButton::Kind active() const { return activeKind; }
  RailButton* chatsButton() const { return chats; }
  LanPulse* lanPulse() const { return pulse; }

signals:
  void chatsClicked();
  void filesClicked();
  void groupsClicked();
  void broadcastClicked();
  void settingsClicked();
  void themeClicked();
  void diagnosticsClicked();

private:
  RailButton* chats;
  RailButton* files;
  RailButton* groups;
  RailButton* broadcast;
  RailButton* theme;
  RailButton* settings;
  RailButton* diagnostics;
  LanPulse* pulse;
  RailButton::Kind activeKind = RailButton::Chats;
};
