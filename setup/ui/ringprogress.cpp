// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "ringprogress.h"

#include <QPainter>
#include <QPainterPath>

RingProgress::RingProgress(QWidget* parent) : QWidget(parent), anim(this, "shown"), logo(QStringLiteral(":/logo.png")) {
  anim.setDuration(260);
  anim.setEasingCurve(QEasingCurve::OutCubic);
  setMinimumSize(180, 180);
}

void RingProgress::setShown(qreal v) {
  shownValue = v;
  update();
}

void RingProgress::setValue(int percent) {
  target = qBound(0, percent, 100);
  anim.stop();
  anim.setStartValue(shownValue);
  anim.setEndValue(qreal(target));
  anim.start();
}

void RingProgress::setDone(bool ok) {
  state = ok ? Success : Failure;
  if(ok)
    setValue(100);
  update();
}

void RingProgress::setFailed() {
  setDone(false);
}

void RingProgress::reset() {
  state = Running;
  anim.stop();
  target = 0;
  shownValue = 0;
  update();
}

void RingProgress::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  p.setRenderHint(QPainter::SmoothPixmapTransform, true);
  const int side = qMin(width(), height()) - 16;
  const QRectF ring(QPointF((width() - side) / 2.0, (height() - side) / 2.0), QSizeF(side, side));
  const qreal pw = 12;
  const QRectF arc = ring.adjusted(pw / 2, pw / 2, -pw / 2, -pw / 2);

  p.setPen(QPen(QColor(0xE3, 0xE8, 0xF2), pw, Qt::SolidLine, Qt::FlatCap));
  p.drawEllipse(arc);

  QColor color(0xF9, 0x73, 0x16);
  if(state == Success)
    color = QColor(0x16, 0xA3, 0x4A);
  else if(state == Failure)
    color = QColor(0xDC, 0x26, 0x26);
  p.setPen(QPen(color, pw, Qt::SolidLine, Qt::RoundCap));
  const qreal span = (state == Running ? shownValue : 100.0) * 16 * 360 / 100.0;
  if(span > 0)
    p.drawArc(arc, 90 * 16, int(-span));

  // centre: logo while running, mark when finished
  const QRectF inner = arc.adjusted(pw + 8, pw + 8, -pw - 8, -pw - 8);
  if(state == Running) {
    if(!logo.isNull()) {
      p.drawPixmap(inner.toRect(), logo);
    }
    p.setPen(QColor(0x0B, 0x1F, 0x4D));
    QFont f = font();
    f.setBold(true);
    f.setPixelSize(int(inner.height() * 0.2));
    p.setFont(f);
    // percentage sits on a soft pill under the logo
    const QRectF pill(inner.center().x() - 34, inner.bottom() - 18, 68, 30);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 230));
    p.drawRoundedRect(pill, 15, 15);
    p.setPen(QColor(0x0B, 0x1F, 0x4D));
    p.setFont(QFont(font().family(), 11, QFont::Bold));
    p.drawText(pill, Qt::AlignCenter, QString::number(int(shownValue + 0.5)) + QLatin1Char('%'));
  } else {
    p.setPen(QPen(color, 10, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const QPointF c = inner.center();
    const qreal s = inner.width() * 0.28;
    if(state == Success) {
      QPainterPath check;
      check.moveTo(c.x() - s, c.y());
      check.lineTo(c.x() - s * 0.25, c.y() + s * 0.75);
      check.lineTo(c.x() + s, c.y() - s * 0.7);
      p.drawPath(check);
    } else {
      p.drawLine(QPointF(c.x() - s, c.y() - s), QPointF(c.x() + s, c.y() + s));
      p.drawLine(QPointF(c.x() + s, c.y() - s), QPointF(c.x() - s, c.y() + s));
    }
  }
}
