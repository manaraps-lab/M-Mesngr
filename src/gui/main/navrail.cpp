// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "navrail.h"

#include <cmath>
#include <QEnterEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>
#include <QTimer>
#include <QShowEvent>
#include <QHideEvent>

RailButton::RailButton(Kind kind, QWidget* parent)
    : QAbstractButton(parent), kindValue(kind) {
  setFixedSize(48, 48);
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
  case RailButton::Diagnostics:
    //  Network report: signal line over a sheet.
    p.moveTo(6, 3);
    p.lineTo(14, 3);
    p.lineTo(19, 8);
    p.lineTo(19, 20);
    p.quadTo(19, 21, 18, 21);
    p.lineTo(6, 21);
    p.quadTo(5, 21, 5, 20);
    p.lineTo(5, 4);
    p.quadTo(5, 3, 6, 3);
    p.moveTo(14, 3);
    p.lineTo(14, 8);
    p.lineTo(19, 8);
    p.moveTo(8, 15);
    p.lineTo(10.5, 15);
    p.lineTo(12, 11.5);
    p.lineTo(14, 17);
    p.lineTo(15.5, 15);
    p.lineTo(16.5, 15);
    break;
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
    p.setBrush(QColor(0x25, 0x63, 0xEB, 70));
    p.drawRoundedRect(r, 12, 12);
    //  Active indicator: a slim bar on the outer edge of the rail.
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const QRectF bar(rtl ? width() - 3.0 : 0.0, 11, 3, height() - 22);
    p.setBrush(QColor(0x3B, 0x82, 0xF6));
    p.drawRoundedRect(bar, 1.5, 1.5);
  } else if(hovered || hasFocus()) {
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 22));
    p.drawRoundedRect(r, 12, 12);
  }
  const QColor ink = active ? QColor(Qt::white) : (hovered ? QColor(0xE2, 0xE8, 0xF0) : QColor(0x94, 0xA3, 0xB8));
  p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(Qt::NoBrush);
  p.save();
  const qreal scale = 21.0 / 24.0;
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
    badge.moveTopLeft(QPointF(layoutDirection() == Qt::RightToLeft ? 2 : width() - w - 2, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xEF, 0x44, 0x44));
    p.drawRoundedRect(badge, 9, 9);
    p.setPen(QColor(Qt::white));
    p.drawText(badge, Qt::AlignCenter, label);
  }
}

LanPulse::LanPulse(QWidget* parent) : QWidget(parent) {
  setFixedSize(48, 28);
  timer = new QTimer(this);
  timer->setInterval(60);
  connect(timer, &QTimer::timeout, this, &LanPulse::tick);
}

void LanPulse::setOnline(bool online) {
  isOnline = online;
  setToolTip(online ? tr("Connected to the local network") : tr("Not connected to a network"));
  setAccessibleName(toolTip());
  if(online && isVisible())
    timer->start();
  else
    timer->stop();
  update();
}

void LanPulse::tick() {
  phase += 0.045;
  if(phase >= 1.0)
    phase = 0;
  update();
}

void LanPulse::showEvent(QShowEvent* e) {
  QWidget::showEvent(e);
  if(isOnline)
    timer->start();
}

void LanPulse::hideEvent(QHideEvent* e) {
  QWidget::hideEvent(e);
  timer->stop();
}

void LanPulse::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  const QPointF c(width() / 2.0, height() / 2.0);
  const QColor base = isOnline ? QColor(0x10, 0xB9, 0x81) : QColor(0xF5, 0x9E, 0x0B);
  if(isOnline) {
    QColor ring = base;
    ring.setAlphaF(0.55 * (1.0 - phase));
    p.setPen(QPen(ring, 2));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, 4 + 7 * phase, 4 + 7 * phase);
  }
  p.setPen(Qt::NoPen);
  p.setBrush(base);
  p.drawEllipse(c, 4.5, 4.5);
}

NavRail::NavRail(QWidget* parent) : QWidget(parent) {
  setObjectName("navRail");
  setAttribute(Qt::WA_StyledBackground, true);
  setFixedWidth(64);
  QVBoxLayout* col = new QVBoxLayout(this);
  col->setContentsMargins(0, 12, 0, 12);
  col->setSpacing(6);
  col->setAlignment(Qt::AlignHCenter);

  chats = new RailButton(RailButton::Chats, this);
  files = new RailButton(RailButton::Files, this);
  groups = new RailButton(RailButton::Groups, this);
  broadcast = new RailButton(RailButton::Broadcast, this);
  theme = new RailButton(RailButton::ThemeDark, this);
  settings = new RailButton(RailButton::Settings, this);
  diagnostics = new RailButton(RailButton::Diagnostics, this);
  pulse = new LanPulse(this);
  for(RailButton* b : {chats, files, groups, broadcast})
    b->setCheckable(true);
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
  diagnostics->setAccessibleName(tr("Network diagnostics report"));
  diagnostics->setToolTip(tr("Network diagnostics report"));
  theme->setAccessibleName(tr("Appearance"));
  pulse->setOnline(false);

  col->addWidget(chats, 0, Qt::AlignHCenter);
  col->addWidget(groups, 0, Qt::AlignHCenter);
  col->addWidget(files, 0, Qt::AlignHCenter);
  col->addWidget(broadcast, 0, Qt::AlignHCenter);
  col->addStretch(1);
  col->addWidget(theme, 0, Qt::AlignHCenter);
  col->addWidget(pulse, 0, Qt::AlignHCenter);
  col->addWidget(diagnostics, 0, Qt::AlignHCenter);
  col->addWidget(settings, 0, Qt::AlignHCenter);

  connect(chats, &QAbstractButton::clicked, this, [this]() {
    setActive(RailButton::Chats);
    emit chatsClicked();
  });
  connect(files, &QAbstractButton::clicked, this, [this]() {
    setActive(RailButton::Files);
    emit filesClicked();
  });
  connect(groups, &QAbstractButton::clicked, this, [this]() {
    setActive(RailButton::Groups);
    emit groupsClicked();
  });
  connect(broadcast, &QAbstractButton::clicked, this, [this]() {
    setActive(RailButton::Broadcast);
    emit broadcastClicked();
  });
  connect(settings, &QAbstractButton::clicked, this, &NavRail::settingsClicked);
  connect(diagnostics, &QAbstractButton::clicked, this, &NavRail::diagnosticsClicked);
  connect(theme, &QAbstractButton::clicked, this, &NavRail::themeClicked);
}

void NavRail::setActive(RailButton::Kind kind) {
  activeKind = kind;
  chats->setChecked(kind == RailButton::Chats);
  files->setChecked(kind == RailButton::Files);
  groups->setChecked(kind == RailButton::Groups);
  broadcast->setChecked(kind == RailButton::Broadcast);
}

void NavRail::setDark(bool dark) {
  //  The button shows what a click switches to: moon while light, sun while dark.
  theme->setKind(dark ? RailButton::ThemeLight : RailButton::ThemeDark);
  theme->setToolTip(dark ? tr("Switch to light mode") : tr("Switch to dark mode"));
}

void NavRail::setFilesBadge(int count) {
  files->setBadge(count);
}

void NavRail::setChatsBadge(int count) {
  chats->setBadge(count);
}

void NavRail::setLanOnline(bool online) {
  pulse->setOnline(online);
}
