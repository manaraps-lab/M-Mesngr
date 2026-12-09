// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QAbstractButton>
#include <QWidget>

class QLabel;
class QMenu;
class QToolButton;

//  Soft caption button (minimize / maximize / restore / close), painted so it looks the same
//  on every Windows version and follows the light/dark colours of the QSS tokens.
class CaptionButton : public QAbstractButton {
  Q_OBJECT
public:
  enum Kind { Minimize, Maximize, Restore, Close };
  explicit CaptionButton(Kind kind, QWidget* parent = nullptr);
  void setKind(Kind kind);
  Kind kind() const { return kindValue; }
  QSize sizeHint() const override { return QSize(36, 28); }

protected:
  void paintEvent(QPaintEvent* event) override;
  void enterEvent(QEnterEvent* event) override;
  void leaveEvent(QEvent* event) override;

private:
  Kind kindValue;
  bool hovered = false;
};

//  Custom title bar of the frameless main window: logo + app name on the leading edge
//  (right in Arabic), menu and window controls on the trailing edge (left in Arabic).
class TitleBar : public QWidget {
  Q_OBJECT
public:
  explicit TitleBar(QWidget* parent = nullptr);
  void setMenu(QMenu* menu);
  void setMaximized(bool maximized);
  void setTitle(const QString& text);
  CaptionButton* minimizeButton() const { return minBtn; }
  CaptionButton* maximizeButton() const { return maxBtn; }
  CaptionButton* closeButton() const { return closeBtn; }

signals:
  void minimizeRequested();
  void maximizeToggled();
  void closeRequested();

protected:
  void mousePressEvent(QMouseEvent* event) override;
  void mouseDoubleClickEvent(QMouseEvent* event) override;
  void changeEvent(QEvent* event) override;

private:
  QLabel* mark;
  QLabel* name;
  QToolButton* menuBtn;
  CaptionButton* minBtn;
  CaptionButton* maxBtn;
  CaptionButton* closeBtn;
};

//  Lets a frameless top-level window be resized from its edges and corners (system resize,
//  so Windows snapping works). Installed on the application; only touches mouse events that
//  belong to the given window. Does nothing while the window is maximized or full screen.
class FramelessResizer : public QObject {
  Q_OBJECT
public:
  explicit FramelessResizer(QWidget* target, int margin = 6);
  ~FramelessResizer() override;
  static Qt::Edges edgesAt(const QPoint& local, const QSize& size, int margin);

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  void setCursorFor(Qt::Edges edges);
  QWidget* target;
  int margin;
  bool cursorSet = false;
};
