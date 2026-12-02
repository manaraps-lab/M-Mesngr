// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "navrail.h"

#include <cmath>
#include <QEnterEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

RailButton::RailButton(Kind kind, QWidget* parent)
    : QAbstractButton(parent), kindValue(kind) {
  setFixedSize(52, 52);
  setCursor(Qt::PointingHandCursor);
  setFocusPolicy(Qt::TabFocus);
  setAttribute(Qt::WA_Hover, true);
}

void RailButton::setKind(Kind kind) {
  kindValue = kind;
  update();
}

void RailButton::setBadge(int count) {
  badgeCount = qMax(0, count);
  update();
}

void RailButton::enterEvent(QEnterEvent* event) {
  hovered = true;
  update();
  QAbstractButton::enterEvent(event);
}

void RailButton::leaveEvent(QEvent* event) {
  hovered = false;
  update();
  QAbstractButton::leaveEvent(event);
}

namespace {
const qreal kPi = 3.14159265358979323846;
//  Glyphs on a 24x24 grid, stroke only (same look as the design boards).
QPainterPath glyph(RailButton::Kind kind) {
  QPainterPath p;
  switch(kind) {
  case RailButton::Chats:
    p.moveTo(5, 3);
    p.lineTo(19, 3);
    p.quadTo(21, 3, 21, 5);
    p.lineTo(21, 15);
    p.quadTo(21, 17, 19, 17);
    p.lineTo(7, 17);
    p.lineTo(3, 21);
    p.lineTo(3, 5);
    p.quadTo(3, 3, 5, 3);
    break;
  case RailButton::Files:
    p.moveTo(3, 7);
    p.quadTo(3, 5, 5, 5);
    p.lineTo(9, 5);
    p.lineTo(11, 7);
    p.lineTo(19, 7);
    p.quadTo(21, 7, 21, 9);
    p.lineTo(21, 17);
    p.quadTo(21, 19, 19, 19);
    p.lineTo(5, 19);
    p.quadTo(3, 19, 3, 17);
    p.closeSubpath();
    break;
  case RailButton::Groups:
    p.addEllipse(QPointF(9, 8), 3.5, 3.5);
    p.moveTo(2.5, 20);
    p.cubicTo(2.5, 16.4, 5.4, 14, 9, 14);
    p.cubicTo(12.6, 14, 15.5, 16.4, 15.5, 20);
    p.moveTo(16, 4.5);
    p.arcMoveTo(QRectF(12.5, 4.5, 7, 7), 90);
    p.arcTo(QRectF(12.5, 4.5, 7, 7), 90, -180);
    p.moveTo(18, 14.4);
    p.cubicTo(20, 15.1, 21.5, 16.8, 21.5, 20);
    break;
  case RailButton::Broadcast:
    p.moveTo(3, 11);
    p.lineTo(3, 13);
    p.lineTo(4, 14);
    p.lineTo(7, 14);
    p.lineTo(13, 18);
    p.lineTo(13, 6);
    p.lineTo(7, 10);
    p.lineTo(4, 10);
    p.closeSubpath();
    p.moveTo(17, 9);
    p.arcMoveTo(QRectF(13, 8, 8, 8), 60);
    p.arcTo(QRectF(13, 8, 8, 8), 60, -120);
    break;
  case RailButton::Settings: {
    p.addEllipse(QPointF(12, 12), 3, 3);
    for(int i = 0; i < 8; i++) {
      const qreal a = i * kPi / 4;
      p.moveTo(12 + 6.2 * std::cos(a), 12 + 6.2 * std::sin(a));
      p.lineTo(12 + 8.6 * std::cos(a), 12 + 8.6 * std::sin(a));
    }
    p.addEllipse(QPointF(12, 12), 6.2, 6.2);
    break;
  }
  case RailButton::ThemeLight: // sun: shown while the app is light -> click goes dark? we show moon
    p.addEllipse(QPointF(12, 12), 4, 4);
    for(int i = 0; i < 8; i++) {
      const qreal a = i * kPi / 4;
      p.moveTo(12 + 6.6 * std::cos(a), 12 + 6.6 * std::sin(a));
      p.lineTo(12 + 9 * std::cos(a), 12 + 9 * std::sin(a));
    }
    break;
  case RailButton::ThemeDark: {
    QPainterPath moon;
    moon.addEllipse(QPointF(12, 12), 8, 8);
    QPainterPath cut;
    cut.addEllipse(QPointF(16, 9), 7, 7);
    p = moon.subtracted(cut);
    break;
  }
  }
  return p;
}
}  // namespace

void RailButton::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
  const bool active = isChecked();
  if(active) {
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x17, 0x56, 0xBF));
    p.drawRoundedRect(r, 16, 16);
  } else if(hovered || hasFocus()) {
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 30));
    p.drawRoundedRect(r, 16, 16);
  }
  const QColor ink = active ? QColor(Qt::white) : QColor(0xB7, 0xC4, 0xE4);
  p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(Qt::NoBrush);
  p.save();
  const qreal scale = 22.0 / 24.0;
  p.translate(r.center() - QPointF(12 * scale, 12 * scale));
  p.scale(scale, scale);
  if(kindValue == ThemeDark) {
    p.setBrush(ink);
    p.setPen(Qt::NoPen);
  }
  p.drawPath(glyph(kindValue));
  p.restore();

  if(badgeCount > 0) {
    const QString label = badgeCount > 99 ? QStringLiteral("99+") : QString::number(badgeCount);
    QFont f = font();
    f.setBold(true);
    f.setPixelSize(11);
    p.setFont(f);
    const int w = qMax(18, QFontMetrics(f).horizontalAdvance(label) + 10);
    QRectF badge(0, 0, w, 18);
    badge.moveTopLeft(QPointF(layoutDirection() == Qt::RightToLeft ? 6 : width() - w - 6, 4));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xF9, 0x73, 0x16));
    p.drawRoundedRect(badge, 9, 9);
    p.setPen(QColor(0x0B, 0x1F, 0x4D));
    p.drawText(badge, Qt::AlignCenter, label);
  }
}

NavRail::NavRail(QWidget* parent) : QWidget(parent) {
  setObjectName("navRail");
  setAttribute(Qt::WA_StyledBackground, true);
  setFixedWidth(76);
  QVBoxLayout* col = new QVBoxLayout(this);
  col->setContentsMargins(0, 18, 0, 18);
  col->setSpacing(8);
  col->setAlignment(Qt::AlignHCenter);

  chats = new RailButton(RailButton::Chats, this);
  files = new RailButton(RailButton::Files, this);
  groups = new RailButton(RailButton::Groups, this);
  broadcast = new RailButton(RailButton::Broadcast, this);
  theme = new RailButton(RailButton::ThemeDark, this);
  settings = new RailButton(RailButton::Settings, this);
  chats->setCheckable(true);
  chats->setChecked(true);
  chats->setAccessibleName(tr("Chats"));
  chats->setToolTip(tr("Chats"));
  files->setAccessibleName(tr("Files"));
  files->setToolTip(tr("Received files and transfers"));
  groups->setAccessibleName(tr("Groups"));
  groups->setToolTip(tr("New group chat"));
  broadcast->setAccessibleName(tr("Broadcast"));
  broadcast->setToolTip(tr("Send a message to everyone"));
  settings->setAccessibleName(tr("Settings"));
  settings->setToolTip(tr("Preferences"));
  theme->setAccessibleName(tr("Appearance"));

  col->addWidget(chats, 0, Qt::AlignHCenter);
  col->addWidget(files, 0, Qt::AlignHCenter);
  col->addWidget(groups, 0, Qt::AlignHCenter);
  col->addWidget(broadcast, 0, Qt::AlignHCenter);
  col->addStretch(1);
  col->addWidget(theme, 0, Qt::AlignHCenter);
  col->addWidget(settings, 0, Qt::AlignHCenter);

  connect(chats, &QAbstractButton::clicked, this, [this]() {
    chats->setChecked(true);
    emit chatsClicked();
  });
  connect(files, &QAbstractButton::clicked, this, &NavRail::filesClicked);
  connect(groups, &QAbstractButton::clicked, this, &NavRail::groupsClicked);
  connect(broadcast, &QAbstractButton::clicked, this, &NavRail::broadcastClicked);
  connect(settings, &QAbstractButton::clicked, this, &NavRail::settingsClicked);
  connect(theme, &QAbstractButton::clicked, this, &NavRail::themeClicked);
}

void NavRail::setDark(bool dark) {
  //  The button shows what a click switches to: moon while light, sun while dark.
  theme->setKind(dark ? RailButton::ThemeLight : RailButton::ThemeDark);
  theme->setToolTip(dark ? tr("Switch to light mode") : tr("Switch to dark mode"));
}

void NavRail::setFilesBadge(int count) {
  files->setBadge(count);
}
