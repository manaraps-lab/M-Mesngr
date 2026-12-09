// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "glyphbutton.h"

#include <QPainter>
#include <QPainterPath>
#include "app/application.h"

GlyphButton::GlyphButton(Kind kind, QWidget* parent) : QToolButton(parent), kindValue(kind) {
  setObjectName("glyphButton");
  setFixedSize(34, 34);
  setAutoRaise(true);
  setCursor(Qt::PointingHandCursor);
  setFocusPolicy(Qt::TabFocus);
  setToolButtonStyle(Qt::ToolButtonIconOnly);
}

void GlyphButton::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  const bool dark = Application::wantsDarkStyle();
  const bool on = isEnabled();
  const bool hot = on && (underMouse() || isDown() || hasFocus());
  if(hot) {
    p.setPen(Qt::NoPen);
    p.setBrush(dark ? QColor(255, 255, 255, isDown() ? 40 : 24) : QColor(0x0F, 0x17, 0x2A, isDown() ? 30 : 16));
    p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 9, 9);
  }
  QColor ink = dark ? QColor(0xCB, 0xD5, 0xE1) : QColor(0x47, 0x55, 0x69);
  if(hot)
    ink = dark ? QColor(0x93, 0xC5, 0xFD) : QColor(0x25, 0x63, 0xEB);
  if(!on)
    ink.setAlphaF(0.35);
  p.setPen(QPen(ink, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(Qt::NoBrush);
  p.translate(width() / 2.0 - 10, height() / 2.0 - 10);
  p.scale(20.0 / 24.0, 20.0 / 24.0);
  QPainterPath g;
  switch(kindValue) {
  case Search:
    g.addEllipse(QPointF(10.5, 10.5), 6.5, 6.5);
    g.moveTo(15.5, 15.5);
    g.lineTo(21, 21);
    break;
  case Share:
    g.moveTo(12, 15);
    g.lineTo(12, 3);
    g.moveTo(7.5, 7.5);
    g.lineTo(12, 3);
    g.lineTo(16.5, 7.5);
    g.moveTo(4, 14);
    g.lineTo(4, 19);
    g.quadTo(4, 21, 6, 21);
    g.lineTo(18, 21);
    g.quadTo(20, 21, 20, 19);
    g.lineTo(20, 14);
    break;
  case Info:
    g.addEllipse(QPointF(12, 12), 9, 9);
    g.moveTo(12, 11);
    g.lineTo(12, 17);
    g.moveTo(12, 7.2);
    g.lineTo(12, 7.3);
    break;
  case Attach:
    g.moveTo(20, 11.5);
    g.lineTo(12.2, 19.3);
    g.cubicTo(9.5, 21.8, 5.6, 18, 8.2, 15.3);
    g.lineTo(15.6, 7.9);
    g.cubicTo(17.3, 6.2, 19.8, 8.7, 18.1, 10.4);
    g.lineTo(11, 17.5);
    break;
  case Shot:
    g.moveTo(3, 8);   g.lineTo(3, 4);  g.lineTo(7, 4);
    g.moveTo(17, 4);  g.lineTo(21, 4); g.lineTo(21, 8);
    g.moveTo(21, 16); g.lineTo(21, 20); g.lineTo(17, 20);
    g.moveTo(7, 20);  g.lineTo(3, 20); g.lineTo(3, 16);
    g.addEllipse(QPointF(12, 12), 3.2, 3.2);
    break;
  case Emoji:
    g.addEllipse(QPointF(12, 12), 9, 9);
    g.moveTo(8, 14.2);
    g.cubicTo(9.2, 16.6, 14.8, 16.6, 16, 14.2);
    g.moveTo(9, 9.6);
    g.lineTo(9, 9.7);
    g.moveTo(15, 9.6);
    g.lineTo(15, 9.7);
    break;
  case More:
    for(int x : {5, 12, 19}) {
      g.moveTo(x, 12);
      g.lineTo(x, 12.1);
    }
    p.setPen(QPen(ink, 2.6, Qt::SolidLine, Qt::RoundCap));
    break;
  }
  p.drawPath(g);
}
