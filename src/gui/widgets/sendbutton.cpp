// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.

#include <QEvent>
#include <QIcon>
#include <QPixmap>
#include <QStyle>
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
  setIcon(QIcon(QPixmap(IDR_SEND, "PNG")));
  const int extent = style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, this);
  setIconSize(QSize(extent, extent));
  updateStyleSheet();
}

void lmcSendButton::updateStyleSheet(void) {
  //  MANARA: orange pill, the one warm accent against the blue/white layout.
  setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  setStyleSheet(QStringLiteral(
    "QToolButton { border: none; border-radius: 14px; padding: 8px 18px; font-weight: 700; color: #FFFFFF;"
    " background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #FF9440, stop:1 #F97316); }"
    "QToolButton:hover { background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #FFA058, stop:1 #FA8333); }"
    "QToolButton:pressed { background: #E8650E; }"
    "QToolButton:disabled { background: #F3D2B3; color: #FFFFFF; }"));
}

void lmcSendButton::changeEvent(QEvent* event) {
  switch(event->type()) {
  case QEvent::StyleChange: {
    const int extent = style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, this);
    setIconSize(QSize(extent, extent));
    break;
  }
  case QEvent::LayoutDirectionChange:
  case QEvent::LanguageChange:
    updateStyleSheet();
    break;
  default:
    break;
  }
  QToolButton::changeEvent(event);
}
