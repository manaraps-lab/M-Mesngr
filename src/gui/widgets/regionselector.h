// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QWidget>

//  Full-screen overlay: the screenshot is shown dimmed, the user drags a rectangle and releases the mouse.
//  Esc or right click cancels. Returns the chosen part of the picture (null when cancelled or too small).
class RegionSelector : public QWidget {
  Q_OBJECT
public:
  //  Pure: the rectangle spanned by two corners, kept inside `bounds`.
  static QRect normalizedRect(const QPoint& a, const QPoint& b, const QRect& bounds);
  static constexpr int kMinSide = 8;
  //  Blocks until the user decides. `screenGeometry` is the logical geometry of the screen the picture came from.
  static QPixmap select(const QPixmap& screenshot, const QRect& screenGeometry);

protected:
  void paintEvent(QPaintEvent* e) override;
  void mousePressEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void mouseReleaseEvent(QMouseEvent* e) override;
  void keyPressEvent(QKeyEvent* e) override;

private:
  explicit RegionSelector(const QPixmap& shot, QWidget* parent = nullptr);
  QPixmap shot;
  QPoint start, current;
  bool dragging = false;
  bool done = false;
  QRect chosen;
signals:
  void finished();
};
