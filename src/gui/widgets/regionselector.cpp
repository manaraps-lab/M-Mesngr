// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include "regionselector.h"

#include <QEventLoop>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

QRect RegionSelector::normalizedRect(const QPoint& a, const QPoint& b, const QRect& bounds) {
  const int x1 = qBound(bounds.left(), qMin(a.x(), b.x()), bounds.right());
  const int y1 = qBound(bounds.top(), qMin(a.y(), b.y()), bounds.bottom());
  const int x2 = qBound(bounds.left(), qMax(a.x(), b.x()), bounds.right());
  const int y2 = qBound(bounds.top(), qMax(a.y(), b.y()), bounds.bottom());
  return QRect(QPoint(x1, y1), QPoint(x2, y2));
}

RegionSelector::RegionSelector(const QPixmap& s, QWidget* parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool), shot(s) {
  setAttribute(Qt::WA_DeleteOnClose, false);
  setCursor(Qt::CrossCursor);
  setMouseTracking(true);
}

void RegionSelector::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.drawPixmap(rect(), shot);
  p.fillRect(rect(), QColor(11, 31, 77, 120));
  if(dragging || !chosen.isNull()) {
    const QRect r = normalizedRect(start, current, rect());
    p.drawPixmap(r, shot, QRect(r.topLeft() * shot.devicePixelRatio(), r.size() * shot.devicePixelRatio()));
    p.setPen(QPen(QColor(249, 115, 22), 2));
    p.drawRect(r);
  }
}

void RegionSelector::mousePressEvent(QMouseEvent* e) {
  if(e->button() == Qt::RightButton) {
    chosen = QRect();
    done = true;
    emit finished();
    return;
  }
  start = current = e->pos();
  dragging = true;
  update();
}

void RegionSelector::mouseMoveEvent(QMouseEvent* e) {
  if(!dragging)
    return;
  current = e->pos();
  update();
}

void RegionSelector::mouseReleaseEvent(QMouseEvent* e) {
  if(!dragging || e->button() != Qt::LeftButton)
    return;
  current = e->pos();
  dragging = false;
  const QRect r = normalizedRect(start, current, rect());
  chosen = (r.width() >= kMinSide && r.height() >= kMinSide) ? r : QRect();
  done = true;
  emit finished();
}

void RegionSelector::keyPressEvent(QKeyEvent* e) {
  if(e->key() == Qt::Key_Escape) {
    chosen = QRect();
    done = true;
    emit finished();
  }
}

QPixmap RegionSelector::select(const QPixmap& screenshot, const QRect& screenGeometry) {
  if(screenshot.isNull())
    return QPixmap();
  RegionSelector sel(screenshot);
  sel.setGeometry(screenGeometry);
  QEventLoop loop;
  connect(&sel, &RegionSelector::finished, &loop, &QEventLoop::quit);
  sel.show();
  sel.raise();
  sel.activateWindow();
  sel.setFocus();
  loop.exec();
  sel.hide();
  if(sel.chosen.isNull())
    return QPixmap();
  const qreal dpr = screenshot.devicePixelRatio();
  return screenshot.copy(QRect(sel.chosen.topLeft() * dpr, sel.chosen.size() * dpr));
}
