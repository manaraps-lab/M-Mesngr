// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.

#include <QEvent>
#include <QIcon>
#include <QPixmap>
#include <QStyle>
#include <QPainter>
#include <QPainterPath>
#include "core/uidefinitions.h"
#include "sendbutton.h"

lmcSendButton::lmcSendButton(QWidget* parent)
    : QToolButton(parent) {
  setFocusPolicy(Qt::NoFocus);
  QSizePolicy policy(QSizePolicy::Minimum, QSizePolicy::Expanding);
  policy.setHorizontalStretch(0);
  policy.setVerticalStretch(0);
  setSizePolicy(policy);
  setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  updateStyleSheet();
}

void lmcSendButton::updateStyleSheet(void) {
  //  MANARA v32: prominent royal-blue pill with a white paper-plane (mirrored in right-to-left UIs).
  setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  setStyleSheet(QStringLiteral(
    "QToolButton { border: none; border-radius: 18px; padding: 9px 22px; font-weight: 700; color: #FFFFFF;"
    " background: #2563EB; }"
    "QToolButton:hover { background: #1D4ED8; }"
    "QToolButton:pressed { background: #1E40AF; }"
    "QToolButton:disabled { background: #94A3B8; color: #FFFFFF; }"));
  const qreal dpr = 2.0;
  QPixmap pm(int(18 * dpr), int(18 * dpr));
  pm.setDevicePixelRatio(dpr);
  pm.fill(Qt::transparent);
  {
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    if(layoutDirection() == Qt::RightToLeft) {
      p.translate(18, 0);
      p.scale(-1, 1);
    }
    QPainterPath plane;
    plane.moveTo(2, 2.5);
    plane.lineTo(16, 9);
    plane.lineTo(2, 15.5);
    plane.lineTo(4.6, 9);
    plane.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawPath(plane);
  }
  setIcon(QIcon(pm));
  setIconSize(QSize(18, 18));
}

void lmcSendButton::changeEvent(QEvent* event) {
  switch(event->type()) {
  case QEvent::StyleChange:
    break;
  case QEvent::LayoutDirectionChange:
  case QEvent::LanguageChange:
    updateStyleSheet();
    break;
  default:
    break;
  }
  QToolButton::changeEvent(event);
}
